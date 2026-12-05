#pragma once

#include <d2d1.h>

namespace presentation {

struct Theme {
    static constexpr D2D1_COLOR_F color(unsigned hex, float alpha = 1.0f) {
        return { ((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f,
                 (hex & 255) / 255.0f, alpha };
    }

    static constexpr D2D1_COLOR_F backgroundTop()    { return color(0x1C1E19); }
    static constexpr D2D1_COLOR_F backgroundBottom() { return color(0x121410); }
    static constexpr D2D1_COLOR_F panel()            { return color(0x1E211B); }
    static constexpr D2D1_COLOR_F panelBorder()      { return color(0x383D32); }
    static constexpr D2D1_COLOR_F plot()             { return color(0x151813); }
    static constexpr D2D1_COLOR_F field()            { return color(0x141711); }
    static constexpr D2D1_COLOR_F fieldBorder()      { return color(0x464D3F); }
    static constexpr D2D1_COLOR_F grid()             { return color(0x66735D, 0.19f); }

    static constexpr D2D1_COLOR_F textPrimary()   { return color(0xF1F4EA); }
    static constexpr D2D1_COLOR_F textSecondary() { return color(0xB8C1B2); }
    static constexpr D2D1_COLOR_F textMuted()     { return color(0x929D8C); }

    static constexpr D2D1_COLOR_F accent()      { return color(0xCFF75D); }
    static constexpr D2D1_COLOR_F accentHover() { return color(0xE1FF91); }
    static constexpr D2D1_COLOR_F accentInk()   { return color(0x1B220D); }
    static constexpr D2D1_COLOR_F success()     { return color(0xCFF75D); }
    static constexpr D2D1_COLOR_F warning()     { return color(0xF1CA79); }
    static constexpr D2D1_COLOR_F danger()      { return color(0xFFA69A); }
    static constexpr D2D1_COLOR_F buttonFace()  { return color(0x292E24); }
    static constexpr D2D1_COLOR_F buttonHover() { return color(0x363F2F); }
    static constexpr D2D1_COLOR_F track()       { return color(0x3A4433); }
    static constexpr D2D1_COLOR_F spectrumLow() { return color(0xD1FB64); }
    static constexpr D2D1_COLOR_F spectrumHigh(){ return color(0x7DAE92); }

    static constexpr int kBandCount = 110;
    static constexpr int kFftSize = 2048;
    static constexpr float kBarFall = 0.14f;
    static constexpr float kPeakFall = 0.028f;
};

}
