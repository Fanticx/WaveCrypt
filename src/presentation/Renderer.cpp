#include "presentation/Renderer.h"

#include <algorithm>
#include <cmath>

namespace presentation {
namespace {

constexpr float kMargin = 32.0f;
constexpr float kCardGap = 18.0f;
constexpr float kCardTop = 88.0f;
constexpr float kCardRadius = 18.0f;
constexpr float kInset = 22.0f;
constexpr float kButtonRadius = 9.0f;
constexpr float kTransportHeight = 68.0f;

template <typename T>
void releaseCom(T*& pointer) {
    if (pointer) {
        pointer->Release();
        pointer = nullptr;
    }
}

D2D1_COLOR_F blend(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
    return D2D1::ColorF(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                       a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
}

D2D1_COLOR_F opacity(D2D1_COLOR_F color, float alpha) {
    color.a = alpha;
    return color;
}

D2D1_RECT_F rect(float x, float y, float width, float height) {
    return D2D1::RectF(x, y, x + width, y + height);
}

D2D1_RECT_F inset(const D2D1_RECT_F& area, float amount) {
    return D2D1::RectF(area.left + amount, area.top + amount,
                       area.right - amount, area.bottom - amount);
}

float midX(const D2D1_RECT_F& area) { return (area.left + area.right) * 0.5f; }
float midY(const D2D1_RECT_F& area) { return (area.top + area.bottom) * 0.5f; }

std::wstring formatTime(double seconds) {
    const auto total = static_cast<unsigned long long>(std::max(seconds, 0.0));
    const auto twoDigits = [](unsigned long long value) {
        return (value < 10 ? L"0" : L"") + std::to_wstring(value);
    };
    if (total < 3600) return twoDigits(total / 60) + L":" + twoDigits(total % 60);
    return std::to_wstring(total / 3600) + L":" + twoDigits(total / 60 % 60) +
           L":" + twoDigits(total % 60);
}

}

Renderer::~Renderer() {
    release();
}

void Renderer::release() {
    discardDeviceResources();
    for (auto** format : { &m_fontBrand, &m_fontDisplay, &m_fontTitle, &m_fontSection,
                           &m_fontBody, &m_fontSmall, &m_fontButton, &m_fontMono,
                           &m_fontStatus }) {
        releaseCom(*format);
    }
    releaseCom(m_writeFactory);
    releaseCom(m_factory);
}

bool Renderer::createDeviceIndependentResources() {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_factory)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&m_writeFactory)))) {
        return false;
    }

    auto makeFormat = [&](IDWriteTextFormat** format, float size, DWRITE_FONT_WEIGHT weight,
                          const wchar_t* family = L"Segoe UI", bool wrap = false) {
        if (FAILED(m_writeFactory->CreateTextFormat(family, nullptr, weight,
                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"ru-RU",
                format))) {
            return false;
        }

        (*format)->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (!wrap) {
            (*format)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            IDWriteInlineObject* ellipsis = nullptr;
            if (SUCCEEDED(m_writeFactory->CreateEllipsisTrimmingSign(*format, &ellipsis))) {
                const DWRITE_TRIMMING trimming{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                (*format)->SetTrimming(&trimming, ellipsis);
                releaseCom(ellipsis);
            }
        }
        return true;
    };

    return makeFormat(&m_fontBrand, 25.0f, DWRITE_FONT_WEIGHT_BOLD) &&
           makeFormat(&m_fontDisplay, 31.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD) &&
           makeFormat(&m_fontTitle, 23.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD) &&
           makeFormat(&m_fontSection, 16.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD) &&
           makeFormat(&m_fontBody, 14.0f, DWRITE_FONT_WEIGHT_NORMAL) &&
           makeFormat(&m_fontSmall, 12.5f, DWRITE_FONT_WEIGHT_NORMAL) &&
           makeFormat(&m_fontButton, 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD) &&
           makeFormat(&m_fontMono, 12.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Consolas") &&
           makeFormat(&m_fontStatus, 12.5f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", true);
}

bool Renderer::attach(HWND window) {
    m_window = window;
    return createDeviceResources();
}

bool Renderer::createDeviceResources() {
    if (m_target || !m_window || !m_factory) return m_target != nullptr;

    RECT client{};
    GetClientRect(m_window, &client);
    const auto pixelSize = D2D1::SizeU(client.right - client.left, client.bottom - client.top);
    const auto properties = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(), m_dpi, m_dpi);

    if (FAILED(m_factory->CreateHwndRenderTarget(properties,
            D2D1::HwndRenderTargetProperties(m_window, pixelSize), &m_target))) {
        return false;
    }
    m_size = m_target->GetSize();
    m_target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    const D2D1_GRADIENT_STOP background[] = {
        { 0.0f, Theme::backgroundTop() },
        { 1.0f, Theme::backgroundBottom() },
    };
    const D2D1_GRADIENT_STOP glow[] = {
        { 0.0f, Theme::color(0x90AA50, 0.25f) },
        { 0.5f, Theme::color(0x718D45, 0.12f) },
        { 1.0f, Theme::color(0x718D45, 0.0f) },
    };

    ID2D1GradientStopCollection* stops = nullptr;
    if (SUCCEEDED(m_target->CreateGradientStopCollection(background, 2, &stops))) {
        m_target->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0),
                                                D2D1::Point2F(0, m_size.height)),
            stops, &m_backgroundBrush);
        releaseCom(stops);
    }
    if (SUCCEEDED(m_target->CreateGradientStopCollection(glow, 3, &stops))) {
        m_target->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(D2D1::Point2F(), D2D1::Point2F(), 1, 1),
            stops, &m_signalGlow);
        releaseCom(stops);
    }
    if (FAILED(m_target->CreateSolidColorBrush(Theme::textPrimary(), &m_brush)) ||
        !m_backgroundBrush || !m_signalGlow) {
        discardDeviceResources();
        return false;
    }
    return true;
}

void Renderer::discardDeviceResources() {
    releaseCom(m_signalGlow);
    releaseCom(m_backgroundBrush);
    releaseCom(m_brush);
    releaseCom(m_target);
}

void Renderer::resize(UINT width, UINT height) {
    if (width == 0 || height == 0) return;
    m_size = D2D1::SizeF(width / dpiScale(), height / dpiScale());
    if (m_target && FAILED(m_target->Resize(D2D1::SizeU(width, height)))) {
        discardDeviceResources();
    }
}

void Renderer::setDpi(UINT dpi) {
    m_dpi = static_cast<float>(dpi ? dpi : 96);
    if (m_target) {
        m_target->SetDpi(m_dpi, m_dpi);
        m_size = m_target->GetSize();
    }
}

D2D1_RECT_F Renderer::audioCard() const {
    return D2D1::RectF(kMargin, kCardTop, secretCard().left - kCardGap, m_size.height - 56.0f);
}

D2D1_RECT_F Renderer::secretCard() const {
    const float right = m_size.width - kMargin;
    const float width = std::clamp(m_size.width * 0.29f, 310.0f, 380.0f);
    return D2D1::RectF(right - width, kCardTop, right, m_size.height - 56.0f);
}

D2D1_RECT_F Renderer::openButtonArea() const {
    return rect(m_size.width - kMargin - 152.0f, 22.0f, 152.0f, 42.0f);
}

D2D1_RECT_F Renderer::emptyPlot() const {
    const auto card = audioCard();
    return D2D1::RectF(card.left + kInset, card.top + 83.0f,
                       card.right - kInset, card.bottom - kTransportHeight - 15.0f);
}

D2D1_RECT_F Renderer::emptyOpenButtonArea() const {
    const auto plot = emptyPlot();
    return rect(midX(plot) - 89.0f, midY(plot) + 72.0f, 178.0f, 43.0f);
}

D2D1_RECT_F Renderer::rewindButtonArea() const {
    const auto card = audioCard();
    return rect(card.left + kInset, card.bottom - 53.0f, 40.0f, 39.0f);
}

D2D1_RECT_F Renderer::playButtonArea() const {
    const auto rewind = rewindButtonArea();
    return rect(rewind.right + 8.0f, rewind.top, 102.0f, rewind.bottom - rewind.top);
}

D2D1_RECT_F Renderer::passwordArea() const {
    const auto card = secretCard();
    return D2D1::RectF(card.left + kInset, card.top + 197.0f, card.right - kInset,
                       card.top + 242.0f);
}

D2D1_RECT_F Renderer::messageArea() const {
    const auto card = secretCard();
    return D2D1::RectF(card.left + kInset, card.top + 284.0f, card.right - kInset,
                       card.bottom - 120.0f);
}

D2D1_RECT_F Renderer::hideButtonArea() const {
    const auto card = secretCard();
    return D2D1::RectF(card.left + kInset, card.bottom - 104.0f, midX(card) - 5.0f,
                       card.bottom - 60.0f);
}

D2D1_RECT_F Renderer::revealButtonArea() const {
    const auto card = secretCard();
    return D2D1::RectF(midX(card) + 5.0f, card.bottom - 104.0f, card.right - kInset,
                       card.bottom - 60.0f);
}

D2D1_RECT_F Renderer::waveformArea() const {
    const auto plot = emptyPlot();
    const float chartHeight = (plot.bottom - plot.top - 105.0f) * 0.51f;
    return rect(plot.left, plot.top + 31.0f, plot.right - plot.left, chartHeight);
}

D2D1_RECT_F Renderer::spectrumArea() const {
    const auto plot = emptyPlot();
    return D2D1::RectF(plot.left, waveformArea().bottom + 44.0f, plot.right, plot.bottom - 24.0f);
}

void Renderer::fillRounded(const D2D1_RECT_F& area, float radius,
                           const D2D1_COLOR_F& color) {
    m_brush->SetColor(color);
    m_target->FillRoundedRectangle(D2D1::RoundedRect(area, radius, radius), m_brush);
}

void Renderer::strokeRounded(const D2D1_RECT_F& area, float radius,
                             const D2D1_COLOR_F& color, float thickness) {
    m_brush->SetColor(color);
    m_target->DrawRoundedRectangle(D2D1::RoundedRect(area, radius, radius), m_brush, thickness);
}

void Renderer::fillEllipse(float x, float y, float rx, float ry, const D2D1_COLOR_F& color) {
    m_brush->SetColor(color);
    m_target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), rx, ry), m_brush);
}

void Renderer::line(float x, float y, float endX, float endY,
                    const D2D1_COLOR_F& color, float thickness) {
    m_brush->SetColor(color);
    m_target->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(endX, endY), m_brush, thickness);
}

void Renderer::drawLabel(std::wstring_view text, const D2D1_RECT_F& area,
                         IDWriteTextFormat* format, const D2D1_COLOR_F& color, Align align) {
    if (text.empty() || area.left >= area.right || area.top >= area.bottom) return;
    const DWRITE_TEXT_ALIGNMENT alignment[] = {
        DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_TEXT_ALIGNMENT_TRAILING
    };
    format->SetTextAlignment(alignment[static_cast<int>(align)]);
    m_brush->SetColor(color);
    m_target->DrawTextW(text.data(), static_cast<UINT32>(text.size()), format, area,
                        m_brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void Renderer::drawIcon(Icon icon, float x, float y, const D2D1_COLOR_F& color, float scale) {
    const auto segment = [&](float ax, float ay, float bx, float by, float thickness = 1.55f) {
        line(x + ax * scale, y + ay * scale, x + bx * scale, y + by * scale,
             color, thickness * scale);
    };
    const auto box = [&](float left, float top, float width, float height, float radius) {
        strokeRounded(rect(x + left * scale, y + top * scale, width * scale, height * scale),
                      radius * scale, color, 1.55f * scale);
    };

    switch (icon) {
    case Icon::None:
        break;

    case Icon::Wave:
        segment(-11, 0, -8, 0, 1.8f);
        segment(-8, 0, -5, -5, 1.8f);
        segment(-5, -5, -1, 7, 1.8f);
        segment(-1, 7, 3, -8, 1.8f);
        segment(3, -8, 7, 0, 1.8f);
        segment(7, 0, 11, 0, 1.8f);
        break;

    case Icon::Open:
        segment(-8, -4, -8, 6);
        segment(-8, 6, 6, 6);
        segment(6, 6, 9, -2);
        segment(9, -2, -4, -2);
        segment(-4, -2, -7, 5);
        segment(-8, -4, -8, -6);
        segment(-8, -6, -2, -6);
        segment(-2, -6, 0, -4);
        segment(0, -4, 6, -4);
        break;

    case Icon::Play: {
        ID2D1PathGeometry* triangle = nullptr;
        ID2D1GeometrySink* sink = nullptr;
        if (SUCCEEDED(m_factory->CreatePathGeometry(&triangle)) &&
            SUCCEEDED(triangle->Open(&sink))) {
            sink->BeginFigure(D2D1::Point2F(x - 4 * scale, y - 6 * scale), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(D2D1::Point2F(x + 6 * scale, y));
            sink->AddLine(D2D1::Point2F(x - 4 * scale, y + 6 * scale));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            if (SUCCEEDED(sink->Close())) {
                m_brush->SetColor(color);
                m_target->FillGeometry(triangle, m_brush);
            }
        }
        releaseCom(sink);
        releaseCom(triangle);
        break;
    }

    case Icon::Pause:
        segment(-3, -6, -3, 6, 2.5f);
        segment(3, -6, 3, 6, 2.5f);
        break;

    case Icon::Rewind:
        segment(-6, -6, -6, 6);
        segment(5, -6, -4, 0);
        segment(-4, 0, 5, 6);
        segment(5, 6, 5, -6);
        break;

    case Icon::Lock:
    case Icon::Unlock:
        box(-6.5f, -1.0f, 13.0f, 9.0f, 2.0f);
        fillEllipse(x, y + 3.4f * scale, 0.95f * scale, 0.95f * scale, color);
        segment(-3.5f, -1, -3.5f, -5);
        segment(-3.5f, -5, -1.5f, -7);
        segment(-1.5f, -7, 1.5f, -7);
        segment(1.5f, -7, 3.5f, -5);
        segment(3.5f, -5, 3.5f, icon == Icon::Lock ? -1.0f : -3.5f);
        break;

    case Icon::Audio:
        segment(-2, 4, -2, -6);
        segment(-2, -6, 6, -8);
        segment(6, -8, 6, 2);
        fillEllipse(x - 4.4f * scale, y + 4.8f * scale, 3.0f * scale, 2.15f * scale, color);
        fillEllipse(x + 3.6f * scale, y + 2.8f * scale, 3.0f * scale, 2.15f * scale, color);
        break;
    }
}

void Renderer::drawHeader() {
    const auto brand = rect(kMargin, 20.0f, 47.0f, 46.0f);
    fillRounded(brand, 13.0f, Theme::accent());
    drawIcon(Icon::Wave, midX(brand), midY(brand), Theme::accentInk(), 1.25f);

    const float x = brand.right + 13.0f;
    drawLabel(L"WaveCrypt", rect(x, 17.0f, 185.0f, 32.0f),
              m_fontBrand, Theme::textPrimary());
    drawLabel(L"Аудио и стеганография", rect(x, 48.0f, 220.0f, 18.0f),
              m_fontSmall, Theme::textSecondary());
}

void Renderer::drawTrackInfo(const Frame& frame) {
    const auto card = audioCard();
    const auto icon = rect(card.left + kInset, card.top + 17.0f, 42.0f, 42.0f);
    fillRounded(icon, 10.0f, Theme::buttonFace());
    strokeRounded(icon, 10.0f, Theme::panelBorder());
    drawIcon(Icon::Audio, midX(icon), midY(icon), Theme::accent());

    const bool loaded = frame.audio && !frame.audio->empty();
    const auto state = rect(card.right - kInset - 113.0f, card.top + 24.0f, 113.0f, 28.0f);
    fillRounded(state, 14.0f, frame.playing ? Theme::color(0x323C24) : Theme::plot());
    strokeRounded(state, 14.0f, Theme::panelBorder());
    const auto stateColor = frame.playing ? Theme::accent() : Theme::textMuted();
    fillEllipse(state.left + 13.0f, midY(state), 2.5f, 2.5f, stateColor);
    drawLabel(frame.playing ? L"Играет" : (loaded ? L"Пауза" : L"Нет файла"),
              D2D1::RectF(state.left + 24.0f, state.top, state.right - 8.0f, state.bottom),
              m_fontSmall, frame.playing ? Theme::accentHover() : Theme::textSecondary());

    const float textX = icon.right + 13.0f;
    const float textWidth = state.left - textX - 12.0f;
    drawLabel(loaded ? std::wstring_view(frame.title) : L"Аудиодорожка",
              rect(textX, card.top + 14.0f, textWidth, 31.0f), m_fontTitle, Theme::textPrimary());
    drawLabel(loaded ? std::wstring_view(frame.subtitle) : L"Осциллограмма и спектр",
              rect(textX, card.top + 44.0f, textWidth, 19.0f), m_fontSmall, Theme::textSecondary());
}

void Renderer::drawEmptyState() {
    const auto plot = emptyPlot();
    fillRounded(plot, 13.0f, Theme::plot());
    strokeRounded(plot, 13.0f, Theme::panelBorder());

    const float centerX = midX(plot);
    const float centerY = midY(plot) - 69.0f;
    const float reach = (plot.right - plot.left) * 0.5f - 23.0f;
    const auto glowBounds = inset(plot, 6.0f);
    m_signalGlow->SetCenter(D2D1::Point2F(centerX, centerY));
    m_signalGlow->SetRadiusX(reach);
    m_signalGlow->SetRadiusY(124.0f);
    m_target->FillRoundedRectangle(D2D1::RoundedRect(glowBounds, 11.0f, 11.0f),
                                   m_signalGlow);

    for (float x = centerX - std::floor(reach / 14.0f) * 14.0f;
         x <= centerX + reach; x += 14.0f) {
        for (float dy = -84.0f; dy <= 84.0f; dy += 14.0f) {
            const float strength = 1.0f - std::abs(dy) / 105.0f;
            fillEllipse(x, centerY + dy, 0.7f, 0.7f,
                        opacity(Theme::accent(), 0.16f * strength));
        }
    }

    for (const float radius : { 31.0f, 47.0f, 63.0f, 78.0f }) {
        m_brush->SetColor(opacity(Theme::accent(), radius > 60.0f ? 0.11f : 0.21f));
        m_target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radius, radius),
                              m_brush, 1.0f);
    }

    line(centerX - reach, centerY, centerX + reach, centerY,
         opacity(Theme::accent(), 0.22f));
    const int columns = static_cast<int>(reach * 2.0f / 4.0f);
    for (int i = 0; i <= columns; ++i) {
        const float p = 2.0f * i / columns - 1.0f;
        const float falloff = 1.0f - std::abs(p);
        const float envelope = falloff * falloff *
            (0.43f + 0.40f * std::abs(std::sin(p * 10.0f + 1.5f)) +
                     0.17f * std::abs(std::cos(p * 23.0f)));
        const float detail = 0.39f + 0.61f * std::abs(std::sin(i * 0.81f + p * p * 40.0f));
        const float height = 2.0f + 63.0f * envelope * detail;
        const float x = centerX + p * reach;
        const float strength = std::min(0.95f, 0.12f + envelope * 0.85f);
        line(x, centerY - height, x, centerY + height,
             opacity(Theme::accent(), strength), 1.65f);
        if (envelope > 0.37f) {
            line(x, centerY - height, x, centerY + height,
                 opacity(Theme::accent(), 0.045f), 5.5f);
        }
    }

    const float y = midY(plot);
    const auto textBox = [&](float offset, float height) {
        return D2D1::RectF(plot.left + 15.0f, y + offset, plot.right - 15.0f, y + offset + height);
    };
    drawLabel(L"Добавьте аудиофайл", textBox(0.0f, 44.0f),
              m_fontDisplay, Theme::textPrimary(), Align::Center);
    drawLabel(L"Перетащите файл сюда или выберите его на диске.", textBox(42.0f, 23.0f),
              m_fontBody, Theme::textSecondary(), Align::Center);
    drawLabel(L"WAV / MP3 / M4A / AAC / WMA / FLAC", textBox(123.0f, 23.0f),
              m_fontMono, Theme::textMuted(), Align::Center);
}

void Renderer::drawWaveform(const Frame& frame) {
    const auto area = waveformArea();
    const auto graph = inset(area, 9.0f);
    const auto audio = frame.audio;
    const size_t frames = audio->frameCount();
    const size_t span = std::min<size_t>(frames, audio->sampleRate() / 25);
    const float duration = audio->sampleRate() ? 1000.0f * span / audio->sampleRate() : 0.0f;

    drawLabel(L"Осциллограмма", D2D1::RectF(area.left, area.top - 30.0f, area.right, area.top),
              m_fontSection, Theme::textPrimary());
    drawLabel(std::to_wstring(std::lround(duration)) + L" мс",
              D2D1::RectF(area.right - 95.0f, area.top - 30.0f, area.right, area.top),
              m_fontMono, Theme::textMuted(), Align::Right);
    fillRounded(area, 9.0f, Theme::plot());
    strokeRounded(area, 9.0f, Theme::panelBorder());

    const float width = graph.right - graph.left;
    const float height = graph.bottom - graph.top;
    const float center = midY(graph);
    for (int step = 1; step < 12; ++step) {
        const float x = graph.left + width * step / 12.0f;
        line(x, graph.top, x, graph.bottom, Theme::grid());
    }
    for (int step = 1; step < 4; ++step) {
        const float y = graph.top + height * step / 4.0f;
        line(graph.left, y, graph.right, y, step == 2 ? Theme::track() : Theme::grid());
    }
    if (span < 2 || width < 6.0f) return;

    const size_t position = std::min(frame.positionFrames, frames);
    const size_t start = std::min(position - std::min(position, span / 2), frames - span);
    const int points = std::clamp(static_cast<int>(width), 6, 900);
    const float halfHeight = height * 0.48f;
    std::vector<D2D1_POINT_2F> trace;
    trace.reserve(static_cast<size_t>(points));
    for (int i = 0; i < points; ++i) {
        const float fraction = static_cast<float>(i) / (points - 1);
        const double index = fraction * (span - 1);
        const size_t left = static_cast<size_t>(index);
        const float amount = static_cast<float>(index - left);
        const float value = audio->monoAt(start + left);
        const float next = audio->monoAt(start + std::min(left + 1, span - 1));
        trace.push_back(D2D1::Point2F(graph.left + fraction * width,
                                    center - (value + (next - value) * amount) * halfHeight));
    }

    ID2D1PathGeometry* shape = nullptr;
    ID2D1GeometrySink* sink = nullptr;
    if (SUCCEEDED(m_factory->CreatePathGeometry(&shape)) && SUCCEEDED(shape->Open(&sink))) {
        sink->BeginFigure(trace.front(), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLines(trace.data() + 1, static_cast<UINT32>(trace.size() - 1));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(sink->Close())) {
            m_brush->SetColor(opacity(Theme::accent(), 0.13f));
            m_target->DrawGeometry(shape, m_brush, 5.0f);
            m_brush->SetColor(Theme::accent());
            m_target->DrawGeometry(shape, m_brush, 1.6f);
        }
    }
    releaseCom(sink);
    releaseCom(shape);
}

void Renderer::drawSpectrum(const Frame& frame) {
    const auto area = spectrumArea();
    const auto graph = inset(area, 9.0f);
    drawLabel(L"Спектр частот", D2D1::RectF(area.left, area.top - 31.0f, area.right, area.top),
              m_fontSection, Theme::textPrimary());
    drawLabel(L"FFT / " + std::to_wstring(Theme::kFftSize),
              D2D1::RectF(area.right - 110.0f, area.top - 31.0f, area.right, area.top),
              m_fontMono, Theme::textMuted(), Align::Right);

    fillRounded(area, 9.0f, Theme::plot());
    strokeRounded(area, 9.0f, Theme::panelBorder());
    const float width = graph.right - graph.left;
    const float height = graph.bottom - graph.top;
    for (int j = 0; j <= 4; ++j) {
        const float y = graph.top + height * j / 4.0f;
        line(graph.left, y, graph.right, y, Theme::grid());
    }

    const float binHz = static_cast<float>(frame.audio->sampleRate()) / Theme::kFftSize;
    const float maxBin = Theme::kFftSize / 2.0f;
    struct FrequencyTick { float hz; const wchar_t* label; };
    const FrequencyTick ticks[] = {
        { 50.0f, L"50 Гц" }, { 100.0f, L"100 Гц" }, { 500.0f, L"500 Гц" },
        { 1000.0f, L"1 кГц" }, { 5000.0f, L"5 кГц" },
        { 10000.0f, L"10 кГц" }, { 20000.0f, L"20 кГц" }
    };
    float lastTick = graph.left - 58.0f;
    for (const auto& tick : ticks) {
        if (tick.hz <= binHz || tick.hz >= maxBin * binHz || binHz == 0.0f) continue;
        const float x = graph.left + width * std::log(tick.hz / binHz) / std::log(maxBin);
        if (x - lastTick < 56.0f) continue;
        line(x, graph.top, x, graph.bottom, Theme::grid());
        const float labelX = std::clamp(x - 26.0f, area.left, area.right - 52.0f);
        drawLabel(tick.label, rect(labelX, area.bottom + 2.0f, 52.0f, 20.0f),
                  m_fontSmall, Theme::textMuted(), Align::Center);
        lastTick = x;
    }

    const float slot = width / static_cast<float>(m_bars.size());
    const float barWidth = std::max(0.9f, slot * 0.66f);
    for (size_t i = 0; i < m_bars.size(); ++i) {
        const float target = frame.spectrum ? frame.spectrum->at(i) : 0.0f;
        m_bars[i] = target > m_bars[i] ? target : m_bars[i] + (target - m_bars[i]) * Theme::kBarFall;
        m_peaks[i] = std::max(m_bars[i], m_peaks[i] - Theme::kPeakFall);

        const float x = graph.left + slot * i + (slot - barWidth) * 0.5f;
        const float barHeight = m_bars[i] * height;
        const auto color = blend(Theme::spectrumLow(), Theme::spectrumHigh(),
                                 static_cast<float>(i) / (m_bars.size() - 1));
        if (barHeight >= 1.0f) {
            const auto top = graph.bottom - barHeight;
            fillRounded(rect(x, top, barWidth, barHeight), 1.3f, opacity(color, 0.64f));
            fillRounded(rect(x, top, barWidth, std::min(2.0f, barHeight)), 1.0f, color);
        }
        if (m_peaks[i] - m_bars[i] > 0.025f) {
            const float peakY = graph.bottom - m_peaks[i] * height;
            fillRounded(rect(x, peakY, barWidth, 1.5f), 0.7f, opacity(color, 0.75f));
        }
    }
}

void Renderer::drawTransport(const Frame& frame) {
    const auto card = audioCard();
    const auto play = playButtonArea();
    const float lineY = card.bottom - kTransportHeight;
    line(card.left + 1.0f, lineY, card.right - 1.0f, lineY, Theme::panelBorder());

    const bool loaded = frame.audio && !frame.audio->empty();
    const double duration = loaded ? frame.audio->durationSeconds() : 0.0;
    const double position = loaded && frame.audio->sampleRate()
        ? std::min(static_cast<double>(frame.positionFrames) / frame.audio->sampleRate(), duration)
        : 0.0;
    const float timeWidth = duration >= 36000.0 ? 62.0f : (duration >= 3600.0 ? 56.0f : 42.0f);
    const float left = play.right + 17.0f;
    const float right = card.right - kInset;
    const float center = midY(play);

    drawLabel(formatTime(position), rect(left, play.top, timeWidth, play.bottom - play.top),
              m_fontMono, loaded ? Theme::textPrimary() : Theme::textMuted());
    drawLabel(formatTime(duration), rect(right - timeWidth, play.top, timeWidth, play.bottom - play.top),
              m_fontMono, Theme::textMuted(), Align::Right);
    const auto track = D2D1::RectF(left + timeWidth + 6.0f, center - 2.5f,
                                 right - timeWidth - 9.0f, center + 2.5f);
    fillRounded(track, 2.5f, Theme::track());
    if (loaded && duration > 0.0) {
        const float cursor = track.left + static_cast<float>(position / duration) *
                                           (track.right - track.left);
        fillRounded(D2D1::RectF(track.left, track.top, cursor, track.bottom), 2.5f, Theme::accent());
        fillEllipse(cursor, center, 4.5f, 4.5f, Theme::accent());
    }
}

void Renderer::drawSecretPanel(const Frame& frame) {
    const auto card = secretCard();
    const float x = card.left + kInset;
    const float width = card.right - kInset - x;
    const auto icon = rect(x, card.top + 21.0f, 44.0f, 44.0f);
    fillRounded(icon, 12.0f, Theme::color(0x313B24));
    strokeRounded(icon, 12.0f, Theme::color(0x465632));
    drawIcon(Icon::Lock, midX(icon), midY(icon), Theme::accent(), 1.18f);

    drawLabel(L"Скрытое сообщение", rect(x, card.top + 75.0f, width, 37.0f),
              m_fontTitle, Theme::textPrimary());
    drawLabel(L"Спрячьте текст в аудиофайле", rect(x, card.top + 117.0f, width, 21.0f),
              m_fontBody, Theme::textSecondary());
    drawLabel(L"или достаньте его с помощью пароля.", rect(x, card.top + 137.0f, width, 21.0f),
              m_fontBody, Theme::textSecondary());

    const auto field = [&](const D2D1_RECT_F& area, std::wstring_view title, bool focused) {
        drawLabel(title, rect(x, area.top - 28.0f, width, 23.0f), m_fontButton, Theme::textPrimary());
        fillRounded(area, kButtonRadius, Theme::field());
        strokeRounded(area, kButtonRadius, focused ? Theme::accent() : Theme::fieldBorder(),
                      focused ? 1.5f : 1.0f);
    };
    field(passwordArea(), L"Пароль", frame.passwordFocused);
    field(messageArea(), L"Сообщение", frame.messageFocused);

    line(x, card.bottom - 45.0f, card.right - kInset, card.bottom - 45.0f, Theme::panelBorder());
    drawLabel(frame.audio ? L"Скрытие создаёт отдельную копию файла" : L"Для работы откройте аудиофайл",
              rect(x, card.bottom - 41.0f, width, 33.0f), m_fontSmall, Theme::textMuted());
}

void Renderer::drawButtons(const Frame& frame) {
    if (!frame.buttons) return;
    for (const auto& button : *frame.buttons) {
        const auto area = button.bounds;
        auto background = button.primary ? Theme::accent() : Theme::buttonFace();
        auto foreground = button.primary ? Theme::accentInk() : Theme::textPrimary();

        if (!button.enabled) {
            background = Theme::color(button.primary ? 0x303626 : 0x242821);
            foreground = Theme::color(0x899180);
        } else if (button.pressed) {
            background = blend(background, Theme::plot(), 0.23f);
        } else if (button.hovered) {
            background = button.primary ? Theme::accentHover() : Theme::buttonHover();
        }

        const bool filled = button.primary && button.enabled;
        fillRounded(area, kButtonRadius, background);
        if (!filled) strokeRounded(area, kButtonRadius, Theme::panelBorder());
        if (button.focused) {
            strokeRounded(inset(area, -3.0f), kButtonRadius + 3.0f, Theme::accent(), 1.3f);
        }

        if (button.caption.empty()) {
            drawIcon(button.icon, midX(area), midY(area), foreground);
            continue;
        }

        auto title = inset(area, 2.0f);
        if (button.icon != Icon::None) {
            const float iconX = area.left + (area.right - area.left) * 0.13f + 3.0f;
            drawIcon(button.icon, iconX, midY(area), foreground);
            title.left = iconX + 11.0f;
            title.right -= 7.0f;
        }
        drawLabel(button.caption, title, m_fontButton, foreground, Align::Center);
    }
}

void Renderer::drawFooter(const Frame& frame) {
    const float center = m_size.height - 28.0f;
    const float shortcutsX = m_size.width - kMargin - 318.0f;
    const auto statusArea = D2D1::RectF(kMargin + 15.0f, center - 17.0f,
                                      shortcutsX - 18.0f, center + 17.0f);
    fillEllipse(kMargin + 3.0f, center, 3.0f, 3.0f, frame.statusColor);
    drawLabel(frame.statusText, statusArea, m_fontStatus, frame.statusColor);

    const auto shortcut = [&](float x, float width, std::wstring_view key,
                              std::wstring_view description, float labelWidth) {
        const auto keyArea = rect(x, center - 10.0f, width, 20.0f);
        fillRounded(keyArea, 5.0f, Theme::panel());
        strokeRounded(keyArea, 5.0f, Theme::panelBorder());
        drawLabel(key, keyArea, m_fontSmall, Theme::textPrimary(), Align::Center);
        drawLabel(description, rect(keyArea.right + 7.0f, center - 11.0f, labelWidth, 22.0f),
                  m_fontSmall, Theme::textSecondary());
    };
    shortcut(shortcutsX, 56.0f, L"Пробел", L"Пуск / пауза", 78.0f);
    shortcut(shortcutsX + 151.0f, 21.0f, L"R", L"В начало", 59.0f);
    shortcut(shortcutsX + 249.0f, 21.0f, L"O", L"Открыть", 53.0f);
}

bool Renderer::draw(const Frame& frame) {
    if (!createDeviceResources()) return false;
    if (m_size.width < 1.0f || m_size.height < 1.0f) return true;

    m_target->BeginDraw();
    m_backgroundBrush->SetEndPoint(D2D1::Point2F(0, m_size.height));
    m_target->FillRectangle(rect(0, 0, m_size.width, m_size.height), m_backgroundBrush);

    drawHeader();
    for (const auto& card : { audioCard(), secretCard() }) {
        fillRounded(card, kCardRadius, Theme::panel());
        strokeRounded(card, kCardRadius, Theme::panelBorder());
    }
    drawTrackInfo(frame);
    const auto* samples = frame.audio ? frame.audio->samples().data() : nullptr;
    if (samples != m_sampleData) {
        m_bars.fill(0.0f);
        m_peaks.fill(0.0f);
        m_sampleData = samples;
    }
    if (frame.audio && !frame.audio->empty()) {
        drawWaveform(frame);
        drawSpectrum(frame);
    } else {
        drawEmptyState();
    }
    drawTransport(frame);
    drawSecretPanel(frame);
    drawButtons(frame);
    drawFooter(frame);

    const HRESULT result = m_target->EndDraw();
    if (result == D2DERR_RECREATE_TARGET) discardDeviceResources();
    return SUCCEEDED(result);
}

}
