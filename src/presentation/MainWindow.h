#pragma once

#include <windows.h>
#include <shellapi.h>

#include <optional>
#include <string>
#include <vector>

#include "composition/CompositionRoot.h"
#include "domain/AudioBuffer.h"
#include "domain/Spectrum.h"
#include "presentation/Renderer.h"

namespace presentation {

class MainWindow {
public:
    explicit MainWindow(composition::CompositionRoot& root);
    ~MainWindow();

    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    bool create(HINSTANCE instance);
    void show(int command);
    void openPath(const std::wstring& path);

    int runMessageLoop();

private:
    enum class Action {
        Open,
        OpenEmpty,
        PlayPause,
        Rewind,
        Hide,
        Reveal
    };

    struct ActionButton {
        Action action;
        Button visual;
    };

    static LRESULT CALLBACK windowProcStatic(HWND window, UINT message,
                                             WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    void createChildControls();
    void updateControlFont();
    void layout();
    void render();
    void redraw();
    bool isVisible(const ActionButton& button) const;
    std::optional<size_t> buttonAt(float x, float y) const;
    void updateHover(std::optional<size_t> button);
    void moveFocus(bool backwards);

    void onAction(Action action);
    void onOpenDialog();
    void onHide();
    void onReveal();
    void onDropFiles(HDROP drop);

    void setStatus(const std::wstring& text, const D2D1_COLOR_F& color);
    void setError(const std::wstring& text);
    void setSuccess(const std::wstring& text);

    std::wstring readField(HWND field) const;
    std::wstring buildSubtitle() const;
    std::wstring askSavePath(const std::wstring& sourcePath) const;

    composition::CompositionRoot& m_root;
    Renderer m_renderer;

    HWND m_window = nullptr;
    HWND m_passwordField = nullptr;
    HWND m_messageField = nullptr;
    HFONT m_controlFont = nullptr;
    HBRUSH m_fieldBrush = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;

    std::vector<ActionButton> m_buttons;
    std::vector<Button> m_visuals;
    std::optional<size_t> m_focusedButton;
    std::optional<size_t> m_pressedButton;
    std::optional<size_t> m_hoveredButton;
    bool m_trackingMouse = false;

    domain::AudioBuffer m_audio;
    domain::Spectrum m_spectrum;
    std::optional<size_t> m_spectrumPosition;
    std::wstring m_path;
    std::wstring m_fileName;
    bool m_loaded = false;
    bool m_playbackReady = false;

    std::wstring m_status;
    D2D1_COLOR_F m_statusColor = Theme::textSecondary();
};

}
