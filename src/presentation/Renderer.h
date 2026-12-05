#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "domain/AudioBuffer.h"
#include "domain/Spectrum.h"
#include "presentation/Theme.h"

namespace presentation {

enum class Icon { None, Open, Play, Pause, Rewind, Lock, Unlock, Audio, Wave };

struct Button {
    D2D1_RECT_F bounds{};
    std::wstring caption;
    Icon icon = Icon::None;
    bool hovered = false;
    bool enabled = true;
    bool primary = false;
    bool focused = false;
    bool pressed = false;

    bool contains(float x, float y) const {
        return x >= bounds.left && x < bounds.right &&
               y >= bounds.top && y < bounds.bottom;
    }
};

struct Frame {
    const domain::AudioBuffer* audio = nullptr;
    const domain::Spectrum* spectrum = nullptr;
    size_t positionFrames = 0;
    bool playing = false;

    std::wstring title;
    std::wstring subtitle;

    std::wstring statusText;
    D2D1_COLOR_F statusColor = Theme::textSecondary();

    const std::vector<Button>* buttons = nullptr;
    bool passwordFocused = false;
    bool messageFocused = false;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool createDeviceIndependentResources();
    bool attach(HWND window);
    void resize(UINT width, UINT height);
    void setDpi(UINT dpi);
    void release();
    bool draw(const Frame& frame);

    D2D1_RECT_F openButtonArea() const;
    D2D1_RECT_F emptyOpenButtonArea() const;
    D2D1_RECT_F playButtonArea() const;
    D2D1_RECT_F rewindButtonArea() const;
    D2D1_RECT_F hideButtonArea() const;
    D2D1_RECT_F revealButtonArea() const;
    D2D1_RECT_F passwordArea() const;
    D2D1_RECT_F messageArea() const;
    float dpiScale() const { return m_dpi / 96.0f; }

private:
    enum class Align { Left, Center, Right };

    bool createDeviceResources();
    void discardDeviceResources();

    D2D1_RECT_F audioCard() const;
    D2D1_RECT_F secretCard() const;
    D2D1_RECT_F emptyPlot() const;
    D2D1_RECT_F waveformArea() const;
    D2D1_RECT_F spectrumArea() const;

    void drawHeader();
    void drawTrackInfo(const Frame& frame);
    void drawWaveform(const Frame& frame);
    void drawSpectrum(const Frame& frame);
    void drawTransport(const Frame& frame);
    void drawSecretPanel(const Frame& frame);
    void drawButtons(const Frame& frame);
    void drawEmptyState();
    void drawFooter(const Frame& frame);

    void fillRounded(const D2D1_RECT_F& rect, float radius, const D2D1_COLOR_F& color);
    void strokeRounded(const D2D1_RECT_F& rect, float radius,
                       const D2D1_COLOR_F& color, float thickness = 1.0f);
    void fillEllipse(float x, float y, float rx, float ry, const D2D1_COLOR_F& color);
    void line(float x, float y, float endX, float endY,
              const D2D1_COLOR_F& color, float thickness = 1.0f);
    void drawLabel(std::wstring_view text, const D2D1_RECT_F& rect,
                   IDWriteTextFormat* format, const D2D1_COLOR_F& color,
                   Align align = Align::Left);
    void drawIcon(Icon icon, float x, float y, const D2D1_COLOR_F& color,
                  float scale = 1.0f);

    HWND m_window = nullptr;
    D2D1_SIZE_F m_size{};
    float m_dpi = 96.0f;

    ID2D1Factory* m_factory = nullptr;
    IDWriteFactory* m_writeFactory = nullptr;
    ID2D1HwndRenderTarget* m_target = nullptr;
    ID2D1SolidColorBrush* m_brush = nullptr;
    ID2D1LinearGradientBrush* m_backgroundBrush = nullptr;
    ID2D1RadialGradientBrush* m_signalGlow = nullptr;

    IDWriteTextFormat* m_fontBrand = nullptr;
    IDWriteTextFormat* m_fontDisplay = nullptr;
    IDWriteTextFormat* m_fontTitle = nullptr;
    IDWriteTextFormat* m_fontSection = nullptr;
    IDWriteTextFormat* m_fontBody = nullptr;
    IDWriteTextFormat* m_fontSmall = nullptr;
    IDWriteTextFormat* m_fontButton = nullptr;
    IDWriteTextFormat* m_fontMono = nullptr;
    IDWriteTextFormat* m_fontStatus = nullptr;

    std::array<float, Theme::kBandCount> m_bars{};
    std::array<float, Theme::kBandCount> m_peaks{};
    const int16_t* m_sampleData = nullptr;
};

}
