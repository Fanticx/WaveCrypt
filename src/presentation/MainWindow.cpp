#include "presentation/MainWindow.h"

#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <commctrl.h>

#include <algorithm>
#include <cmath>

#include "infrastructure/PathUtils.h"

#pragma comment(lib, "dwmapi.lib")

namespace presentation {
namespace {

const wchar_t* kClassName = L"WaveCryptMainWindow";
const wchar_t* kAppTitle = L"WaveCrypt";

constexpr UINT_PTR kFrameTimer = 1;
constexpr UINT kFrameIntervalMs = 16;

constexpr int kIdPassword = 1001;
constexpr int kIdMessage = 1002;
constexpr int kIconResource = 1;
constexpr int kInitialWidth = 1140;
constexpr int kInitialHeight = 760;
constexpr int kMinimumWidth = 940;
constexpr int kMinimumHeight = 646;
constexpr DWORD kWindowStyle = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
constexpr DWORD kWindowExStyle = WS_EX_ACCEPTFILES;

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(),
                                           static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                        out.data(), length, nullptr, nullptr);
    return out;
}

std::wstring toWide(const std::string& text) {
    if (text.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
                                           static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                        out.data(), length);
    return out;
}

COLORREF toColorRef(const D2D1_COLOR_F& color) {
    return RGB(std::lround(color.r * 255.0f),
               std::lround(color.g * 255.0f),
               std::lround(color.b * 255.0f));
}

bool contains(const D2D1_RECT_F& bounds, float x, float y) {
    return x >= bounds.left && x < bounds.right && y >= bounds.top && y < bounds.bottom;
}

RECT outerSize(int clientWidth, int clientHeight, UINT dpi) {
    RECT rect{0, 0, MulDiv(clientWidth, dpi, USER_DEFAULT_SCREEN_DPI),
                  MulDiv(clientHeight, dpi, USER_DEFAULT_SCREEN_DPI)};
    AdjustWindowRectExForDpi(&rect, kWindowStyle, FALSE, kWindowExStyle, dpi);
    return rect;
}

void styleTitleBar(HWND window) {
    const BOOL dark = TRUE;
    if (FAILED(DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE,
                                     &dark, sizeof(dark)))) {

        DwmSetWindowAttribute(window, 19, &dark, sizeof(dark));
    }
}

void drawEditCue(HWND window, HDC dc, const wchar_t* cue) {
    if (!dc || GetFocus() == window || GetWindowTextLengthW(window) != 0) return;

    RECT bounds{};
    GetClientRect(window, &bounds);
    const int state = SaveDC(dc);
    if (!state) return;
    const auto font = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
    if (font) SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, toColorRef(Theme::textMuted()));
    DrawTextW(dc, cue, -1, &bounds, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
    RestoreDC(dc, state);
}

LRESULT CALLBACK editCueProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                            UINT_PTR id, DWORD_PTR data) {
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, editCueProc, id);

    const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
    const auto cue = reinterpret_cast<const wchar_t*>(data);
    switch (message) {
    case WM_PAINT: {
        HDC dc = GetDC(window);
        if (dc) {
            drawEditCue(window, dc, cue);
            ReleaseDC(window, dc);
        }
        break;
    }
    case WM_PRINTCLIENT:
        drawEditCue(window, reinterpret_cast<HDC>(wParam), cue);
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_SETTEXT:
        InvalidateRect(window, nullptr, TRUE);
        break;
    }
    return result;
}

}

MainWindow::MainWindow(composition::CompositionRoot& root) : m_root(root) {}

MainWindow::~MainWindow() {
    if (m_controlFont) DeleteObject(m_controlFont);
    if (m_fieldBrush) DeleteObject(m_fieldBrush);
}

bool MainWindow::create(HINSTANCE instance) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (!m_renderer.createDeviceIndependentResources()) {
        MessageBoxW(nullptr,
                    L"Не удалось запустить Direct2D. "
                    L"Обнови драйвер видеокарты и попробуй снова.",
                    kAppTitle, MB_OK | MB_ICONERROR);
        return false;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = windowProcStatic;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kIconResource), IMAGE_ICON,
                                            GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED));
    wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kIconResource), IMAGE_ICON,
                                              GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClassName;

    if (!RegisterClassExW(&wc)) return false;

    m_dpi = GetDpiForSystem();
    const RECT initialSize = outerSize(kInitialWidth, kInitialHeight, m_dpi);
    m_window = CreateWindowExW(
        kWindowExStyle, kClassName, kAppTitle, kWindowStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, initialSize.right - initialSize.left,
        initialSize.bottom - initialSize.top,
        nullptr, nullptr, instance, this);

    if (!m_window) return false;

    styleTitleBar(m_window);
    m_dpi = GetDpiForWindow(m_window);
    m_renderer.setDpi(m_dpi);

    if (!m_renderer.attach(m_window)) {
        MessageBoxW(m_window, L"Не удалось создать поверхность рисования",
                    kAppTitle, MB_OK | MB_ICONERROR);
        return false;
    }

    createChildControls();
    layout();

    setStatus(L"Аудиофайл не выбран", Theme::textSecondary());
    return true;
}

void MainWindow::createChildControls() {
    m_fieldBrush = CreateSolidBrush(toColorRef(Theme::field()));

    HINSTANCE instance = reinterpret_cast<HINSTANCE>(
        GetWindowLongPtrW(m_window, GWLP_HINSTANCE));

    m_passwordField = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_PASSWORD | ES_AUTOHSCROLL,
        0, 0, 0, 0, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kIdPassword)), instance, nullptr);

    m_messageField = CreateWindowExW(
        0, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        0, 0, 0, 0, m_window,
        reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kIdMessage)), instance, nullptr);

    updateControlFont();

    SetWindowSubclass(m_passwordField, editCueProc, 1,
                      reinterpret_cast<DWORD_PTR>(L"Введите пароль"));
    SetWindowSubclass(m_messageField, editCueProc, 1,
                      reinterpret_cast<DWORD_PTR>(L"Введите сообщение"));

    auto makeButton = [](Action action, const wchar_t* caption, Icon icon,
                         bool enabled, bool primary = false) {
        ActionButton button{};
        button.action = action;
        button.visual.caption = caption;
        button.visual.icon = icon;
        button.visual.enabled = enabled;
        button.visual.primary = primary;
        return button;
    };
    m_buttons = {
        makeButton(Action::Open, L"Открыть файл", Icon::Open, true),
        makeButton(Action::OpenEmpty, L"Выбрать аудио", Icon::Open, true, true),
        makeButton(Action::Rewind, L"", Icon::Rewind, false),
        makeButton(Action::PlayPause, L"Пуск", Icon::Play, false),
        makeButton(Action::Hide, L"Спрятать", Icon::Lock, false, true),
        makeButton(Action::Reveal, L"Достать", Icon::Unlock, false),
    };
}

void MainWindow::updateControlFont() {
    HFONT font = CreateFontW(-MulDiv(15, m_dpi, USER_DEFAULT_SCREEN_DPI),
                             0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!font) return;

    for (HWND field : { m_passwordField, m_messageField }) {
        if (!field) continue;
        SendMessageW(field, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(field, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    }
    if (m_controlFont) DeleteObject(m_controlFont);
    m_controlFont = font;
}

void MainWindow::show(int command) {
    ShowWindow(m_window, command);
    UpdateWindow(m_window);
    SetTimer(m_window, kFrameTimer, kFrameIntervalMs, nullptr);
}

void MainWindow::layout() {
    if (!m_passwordField || !m_messageField) return;

    for (ActionButton& item : m_buttons) {
        switch (item.action) {
        case Action::Open:      item.visual.bounds = m_renderer.openButtonArea(); break;
        case Action::OpenEmpty: item.visual.bounds = m_renderer.emptyOpenButtonArea(); break;
        case Action::PlayPause: item.visual.bounds = m_renderer.playButtonArea(); break;
        case Action::Rewind:    item.visual.bounds = m_renderer.rewindButtonArea(); break;
        case Action::Hide:      item.visual.bounds = m_renderer.hideButtonArea(); break;
        case Action::Reveal:    item.visual.bounds = m_renderer.revealButtonArea(); break;
        }
    }

    const float scale = m_renderer.dpiScale();
    auto pixels = [scale](float dip) { return static_cast<int>(std::lround(dip * scale)); };
    auto moveField = [&pixels](HWND field, const D2D1_RECT_F& bounds, bool multiline) {
        const int left = pixels(bounds.left + 12.0f);
        const float insetY = multiline ? 12.0f : std::max((bounds.bottom - bounds.top - 22.0f) / 2.0f, 1.0f);
        const int top = pixels(bounds.top + insetY);
        const int bottom = pixels(multiline ? bounds.bottom - 12.0f : bounds.top + insetY + 22.0f);
        MoveWindow(field, left, top,
                   std::max(pixels(bounds.right - 12.0f) - left, 1),
                   std::max(bottom - top, 1), TRUE);
    };
    moveField(m_passwordField, m_renderer.passwordArea(), false);
    moveField(m_messageField, m_renderer.messageArea(), true);
}

void MainWindow::redraw() {
    InvalidateRect(m_window, nullptr, FALSE);
}

bool MainWindow::isVisible(const ActionButton& button) const {
    return button.action != Action::OpenEmpty || !m_loaded;
}

std::optional<size_t> MainWindow::buttonAt(float x, float y) const {
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const ActionButton& button = m_buttons[i];
        if (isVisible(button) && button.visual.enabled && button.visual.contains(x, y)) {
            return i;
        }
    }
    return std::nullopt;
}

void MainWindow::updateHover(std::optional<size_t> button) {
    if (m_hoveredButton == button) return;
    m_hoveredButton = button;
    redraw();
}

void MainWindow::moveFocus(bool backwards) {
    struct FocusStop {
        HWND window;
        std::optional<size_t> button;
    };
    std::vector<FocusStop> stops;
    stops.reserve(m_buttons.size() + 2);
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const ActionButton& button = m_buttons[i];
        if (button.action == Action::Hide) {
            stops.push_back({m_passwordField, std::nullopt});
            stops.push_back({m_messageField, std::nullopt});
        }
        if (isVisible(button) && button.visual.enabled) {
            stops.push_back({m_window, i});
        }
    }

    const HWND focusedWindow = GetFocus();
    const auto current = std::find_if(stops.begin(), stops.end(),
        [this, focusedWindow](const FocusStop& stop) {
            return stop.window == focusedWindow && stop.button == m_focusedButton;
        });
    const auto next = backwards
        ? (current == stops.begin() ? stops.end() - 1 : current - 1)
        : (current == stops.end() || current + 1 == stops.end() ? stops.begin() : current + 1);
    m_focusedButton = next->button;
    SetFocus(next->window);
    redraw();
}

std::wstring MainWindow::buildSubtitle() const {
    if (!m_loaded) return {};
    return std::to_wstring(m_audio.sampleRate()) + L" Гц  ·  " +
           (m_audio.channels() == 2 ? L"Стерео" : L"Моно");
}

void MainWindow::render() {
    const size_t position = m_playbackReady
        ? std::min(m_root.player().positionFrames(), m_audio.frameCount()) : 0;
    if (m_loaded && m_spectrumPosition != position) {
        m_spectrum = m_root.analyzeSpectrum().execute(m_audio, position);
        m_spectrumPosition = position;
    }
    if (m_playbackReady && m_root.player().isPlaying() && position == m_audio.frameCount()) {
        m_root.player().pause();
    }
    const bool playing = m_playbackReady && m_root.player().isPlaying();

    const HWND focus = GetFocus();
    m_visuals.clear();
    m_visuals.reserve(m_buttons.size());
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const ActionButton& item = m_buttons[i];
        if (!isVisible(item)) continue;

        Button visual = item.visual;
        visual.hovered = m_hoveredButton == i;
        visual.pressed = visual.hovered && m_pressedButton == i;
        visual.focused = visual.enabled && focus == m_window && m_focusedButton == i;
        if (item.action == Action::PlayPause) {
            visual.caption = playing ? L"Пауза" : L"Пуск";
            visual.icon = playing ? Icon::Pause : Icon::Play;
        }
        m_visuals.push_back(std::move(visual));
    }

    Frame frame;
    frame.audio = m_loaded ? &m_audio : nullptr;
    frame.spectrum = &m_spectrum;
    frame.positionFrames = position;
    frame.playing = playing;
    frame.title = m_fileName;
    frame.subtitle = buildSubtitle();
    frame.statusText = m_status;
    frame.statusColor = m_statusColor;
    frame.buttons = &m_visuals;
    frame.passwordFocused = focus == m_passwordField;
    frame.messageFocused = focus == m_messageField;

    m_renderer.draw(frame);
}

void MainWindow::setStatus(const std::wstring& text, const D2D1_COLOR_F& color) {
    m_status = text;
    m_statusColor = color;
    redraw();
}

void MainWindow::setError(const std::wstring& text) {
    setStatus(text, Theme::danger());
}

void MainWindow::setSuccess(const std::wstring& text) {
    setStatus(text, Theme::success());
}

std::wstring MainWindow::readField(HWND field) const {
    if (!field) return {};
    const int length = GetWindowTextLengthW(field);
    if (length <= 0) return {};

    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    text.resize(GetWindowTextW(field, text.data(), length + 1));
    return text;
}

void MainWindow::openPath(const std::wstring& path) {
    auto loaded = m_root.loadTrack().execute(path);
    if (!loaded) {
        setError(toWide(loaded.error()));
        return;
    }

    m_root.player().unload();
    m_audio = std::move(loaded.value());
    m_path = path;
    m_fileName = infrastructure::fileNameOf(path);
    m_loaded = true;
    m_spectrumPosition.reset();

    const domain::Status started = m_root.player().load(m_audio);
    m_playbackReady = static_cast<bool>(started);
    for (ActionButton& item : m_buttons) {
        item.visual.enabled = item.action == Action::PlayPause || item.action == Action::Rewind
            ? m_playbackReady : true;
    }
    if (m_focusedButton && (!isVisible(m_buttons[*m_focusedButton]) ||
                            !m_buttons[*m_focusedButton].visual.enabled)) {
        m_focusedButton.reset();
    }
    if (m_hoveredButton && (!isVisible(m_buttons[*m_hoveredButton]) ||
                            !m_buttons[*m_hoveredButton].visual.enabled)) {
        updateHover(std::nullopt);
    }
    if (!started) {
        m_root.player().unload();
        setError(L"Звук открыт, но воспроизвести не получается: " +
                 toWide(started.error()));
        return;
    }

    m_root.player().play();
    setStatus(L"Аудиофайл загружен", Theme::textSecondary());
}

void MainWindow::onOpenDialog() {
    wchar_t path[MAX_PATH] = L"";

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_window;
    ofn.lpstrFilter =
        L"Звуковые файлы\0*.wav;*.mp3;*.m4a;*.aac;*.wma;*.flac\0"
        L"WAV\0*.wav\0MP3\0*.mp3\0Все файлы\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;

    if (GetOpenFileNameW(&ofn)) {
        openPath(path);
    }
}

std::wstring MainWindow::askSavePath(const std::wstring& sourcePath) const {
    const std::wstring extension = infrastructure::lowerExtension(sourcePath);
    const std::wstring suggestion =
        infrastructure::withoutExtension(infrastructure::fileNameOf(sourcePath)) +
        L"-secret" + extension;

    wchar_t path[MAX_PATH] = L"";
    wcscpy_s(path, suggestion.c_str());

    const std::wstring filter = L"Тот же формат (*" + extension + L")";
    std::wstring filterBuffer = filter;
    filterBuffer.push_back(L'\0');
    filterBuffer += L"*" + extension;
    filterBuffer.push_back(L'\0');
    filterBuffer.push_back(L'\0');

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = m_window;
    ofn.lpstrFilter = filterBuffer.c_str();
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = extension.empty() ? nullptr : extension.c_str() + 1;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;

    if (!GetSaveFileNameW(&ofn)) return {};
    return path;
}

void MainWindow::onHide() {
    if (!m_loaded) {
        setError(L"Сначала открой файл");
        return;
    }

    const std::wstring password = readField(m_passwordField);
    const std::wstring message = readField(m_messageField);

    if (password.empty()) {
        setError(L"Введи пароль");
        SetFocus(m_passwordField);
        return;
    }
    if (message.empty()) {
        setError(L"Введи сообщение, которое надо спрятать");
        SetFocus(m_messageField);
        return;
    }

    const std::wstring destination = askSavePath(m_path);
    if (destination.empty()) return;

    if (_wcsicmp(destination.c_str(), m_path.c_str()) == 0) {
        setError(L"Выбери другое имя: исходный файл перезаписывать нельзя");
        return;
    }

    const domain::SecretMessage secret(toUtf8(message), toUtf8(password));
    const auto result = m_root.hideMessage().execute(m_path, destination, secret);

    if (!result) {
        setError(toWide(result.error()));
        return;
    }

    const application::HideReport& report = result.value();
    const std::wstring text = L"Спрятано " + std::to_wstring(report.messageBytes) +
                              L" байт " + report.carrierDescription + L". Файл «" +
                              infrastructure::fileNameOf(destination) + L"».";

    if (report.concealment == application::Concealment::Container) {
        setStatus(text, Theme::warning());
    } else {
        setSuccess(text);
    }

    SetWindowTextW(m_messageField, L"");
}

void MainWindow::onReveal() {
    if (!m_loaded) {
        setError(L"Сначала открой файл");
        return;
    }

    const std::wstring password = readField(m_passwordField);
    if (password.empty()) {
        setError(L"Введи пароль");
        SetFocus(m_passwordField);
        return;
    }

    const auto result = m_root.revealMessage().execute(m_path, toUtf8(password));
    if (!result) {
        setError(toWide(result.error()));
        return;
    }

    const std::wstring message = toWide(result.value());
    SetWindowTextW(m_messageField, message.c_str());
    setSuccess(L"Сообщение расшифровано и показано в поле «Сообщение»");
}

void MainWindow::onAction(Action action) {
    switch (action) {
    case Action::Open:
    case Action::OpenEmpty:
        onOpenDialog();
        break;

    case Action::PlayPause:
        if (!m_loaded) {
            setError(L"Сначала открой файл");
            break;
        }
        if (!m_playbackReady) break;

        if (m_root.player().isPlaying()) {
            m_root.player().pause();
        } else {
            if (m_root.player().positionFrames() >= m_audio.frameCount()) {
                m_root.player().rewind();
            }
            m_root.player().play();
        }
        break;

    case Action::Rewind:
        if (m_playbackReady) {
            m_root.player().rewind();
            m_root.player().play();
        }
        break;

    case Action::Hide:
        onHide();
        break;

    case Action::Reveal:
        onReveal();
        break;
    }

    redraw();
}

void MainWindow::onDropFiles(HDROP drop) {
    wchar_t path[MAX_PATH] = L"";
    if (DragQueryFileW(drop, 0, path, MAX_PATH)) {
        openPath(path);
    }
    DragFinish(drop);
}

LRESULT CALLBACK MainWindow::windowProcStatic(HWND window, UINT message,
                                              WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;

    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_window = window;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    }

    if (self) {
        return self->handleMessage(window, message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT MainWindow::handleMessage(HWND window, UINT message,
                                  WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_TIMER:
        if (wParam == kFrameTimer && m_playbackReady && m_root.player().isPlaying()) redraw();
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(window, &ps);
        render();
        EndPaint(window, &ps);
        return 0;
    }

    case WM_ERASEBKGND:

        return 1;

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            m_renderer.resize(LOWORD(lParam), HIWORD(lParam));
            layout();
            redraw();
        }
        return 0;

    case WM_DPICHANGED: {
        m_dpi = HIWORD(wParam);
        m_renderer.setDpi(m_dpi);
        updateControlFont();
        const RECT& suggested = *reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window, nullptr, suggested.left, suggested.top,
                     suggested.right - suggested.left, suggested.bottom - suggested.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        redraw();
        return 0;
    }

    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        const RECT minimum = outerSize(kMinimumWidth, kMinimumHeight, m_dpi);
        info->ptMinTrackSize.x = minimum.right - minimum.left;
        info->ptMinTrackSize.y = minimum.bottom - minimum.top;
        return 0;
    }

    case WM_SETCURSOR:
        if (reinterpret_cast<HWND>(wParam) == window && LOWORD(lParam) == HTCLIENT) {
            POINT cursor{};
            if (GetCursorPos(&cursor) && ScreenToClient(window, &cursor)) {
                const float x = static_cast<float>(cursor.x) / m_renderer.dpiScale();
                const float y = static_cast<float>(cursor.y) / m_renderer.dpiScale();
                if (buttonAt(x, y)) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
                if (contains(m_renderer.passwordArea(), x, y) || contains(m_renderer.messageArea(), x, y)) {
                    SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
                    return TRUE;
                }
            }
        }
        break;

    case WM_MOUSEMOVE: {
        if (!m_trackingMouse) {
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, window, 0};
            m_trackingMouse = TrackMouseEvent(&tracking) != FALSE;
        }
        const float x = static_cast<float>(GET_X_LPARAM(lParam)) / m_renderer.dpiScale();
        const float y = static_cast<float>(GET_Y_LPARAM(lParam)) / m_renderer.dpiScale();
        updateHover(buttonAt(x, y));
        return 0;
    }

    case WM_MOUSELEAVE:
        m_trackingMouse = false;
        updateHover(std::nullopt);
        return 0;

    case WM_LBUTTONDOWN: {
        const float x = static_cast<float>(GET_X_LPARAM(lParam)) / m_renderer.dpiScale();
        const float y = static_cast<float>(GET_Y_LPARAM(lParam)) / m_renderer.dpiScale();
        m_focusedButton.reset();
        if (contains(m_renderer.passwordArea(), x, y)) {
            SetFocus(m_passwordField);
        } else if (contains(m_renderer.messageArea(), x, y)) {
            SetFocus(m_messageField);
        } else {
            SetFocus(window);
            m_pressedButton = buttonAt(x, y);
            if (m_pressedButton) {
                updateHover(m_pressedButton);
                SetCapture(window);
            }
        }
        redraw();
        return 0;
    }

    case WM_LBUTTONUP: {
        if (!m_pressedButton) return 0;
        const float x = static_cast<float>(GET_X_LPARAM(lParam)) / m_renderer.dpiScale();
        const float y = static_cast<float>(GET_Y_LPARAM(lParam)) / m_renderer.dpiScale();
        const auto hit = buttonAt(x, y);
        const bool clicked = hit == m_pressedButton;
        m_pressedButton.reset();
        updateHover(hit);
        ReleaseCapture();
        if (clicked) onAction(m_buttons[*hit].action);
        redraw();
        return 0;
    }

    case WM_CAPTURECHANGED:
        if (m_pressedButton) {
            m_pressedButton.reset();
            redraw();
        }
        return 0;

    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        redraw();
        return 0;

    case WM_COMMAND:
        if (LOWORD(wParam) == kIdPassword || LOWORD(wParam) == kIdMessage) {
            if (HIWORD(wParam) == EN_SETFOCUS) m_focusedButton.reset();
            if (HIWORD(wParam) == EN_SETFOCUS || HIWORD(wParam) == EN_KILLFOCUS) redraw();
            return 0;
        }
        break;

    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, toColorRef(Theme::textPrimary()));
        SetBkColor(dc, toColorRef(Theme::field()));
        return reinterpret_cast<LRESULT>(m_fieldBrush);
    }

    case WM_DROPFILES:
        onDropFiles(reinterpret_cast<HDROP>(wParam));
        return 0;

    case WM_KEYDOWN: {
        if ((lParam & (1L << 30)) != 0) return 0;
        switch (wParam) {
        case VK_SPACE:
        case VK_RETURN:
            if (m_focusedButton) {
                const ActionButton& item = m_buttons[*m_focusedButton];
                if (isVisible(item) && item.visual.enabled) onAction(item.action);
            } else if (wParam == VK_SPACE) {
                onAction(Action::PlayPause);
            }
            break;
        case 'R':      onAction(Action::Rewind); break;
        case 'O':      onAction(Action::Open); break;
        case VK_ESCAPE: PostMessageW(window, WM_CLOSE, 0, 0); break;
        default: break;
        }
        return 0;
    }

    case WM_DESTROY:
        KillTimer(window, kFrameTimer);
        m_root.player().unload();
        m_renderer.release();
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }

    return DefWindowProcW(window, message, wParam, lParam);
}

int MainWindow::runMessageLoop() {
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (message.message == WM_KEYDOWN && message.wParam == VK_TAB &&
            (message.hwnd == m_window || message.hwnd == m_passwordField ||
             message.hwnd == m_messageField)) {
            moveFocus(GetKeyState(VK_SHIFT) < 0);
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

}
