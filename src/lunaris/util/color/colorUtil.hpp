#pragma once

#include "imgui.h"

namespace lunaris::color {

constexpr float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

constexpr int byte(float v) { return (int)(clamp01(v) * 255.0f + 0.5f); }

struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    constexpr Color() = default;
    constexpr Color(float red, float green, float blue, float alpha = 1.0f)
        : r(red), g(green), b(blue), a(alpha) {}

    constexpr Color withAlpha(float alpha) const { return { r, g, b, alpha }; }
    constexpr Color fade(float k) const { return { r, g, b, a * clamp01(k) }; }
    constexpr Color mix(const Color& o, float t) const {
        const float k = clamp01(t);
        return { r + (o.r - r) * k, g + (o.g - g) * k, b + (o.b - b) * k, a + (o.a - a) * k };
    }

    constexpr ImU32 u32() const {
        return IM_COL32(byte(r), byte(g), byte(b), byte(a));
    }
    constexpr operator ImU32() const { return u32(); }
    ImVec4 vec4() const { return ImVec4(clamp01(r), clamp01(g), clamp01(b), clamp01(a)); }
};

constexpr Color rgb(int r, int g, int b, int a = 255) {
    return { (float)r / 255.0f, (float)g / 255.0f, (float)b / 255.0f, (float)a / 255.0f };
}

constexpr Color hex(unsigned int rgb24, float alpha = 1.0f) {
    return { (float)((rgb24 >> 16) & 0xFF) / 255.0f, (float)((rgb24 >> 8) & 0xFF) / 255.0f,
             (float)(rgb24 & 0xFF) / 255.0f, alpha };
}

constexpr Color fade(const Color& c, float alpha) { return c.fade(alpha); }

constexpr Color mix(const Color& a, const Color& b, float t) { return a.mix(b, t); }

inline ImU32 fade(ImU32 c, float alpha) {
    const float src = (float)((c >> IM_COL32_A_SHIFT) & 0xFF);
    const ImU32 a = (ImU32)(src * clamp01(alpha) + 0.5f);
    return (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}

inline ImU32 mix(ImU32 a, ImU32 b, float t) {
    const float k = clamp01(t);
    auto channel = [&](int shift) {
        const float x = (float)((a >> shift) & 0xFF), y = (float)((b >> shift) & 0xFF);
        return (ImU32)(x + (y - x) * k + 0.5f) << shift;
    };
    return channel(IM_COL32_R_SHIFT) | channel(IM_COL32_G_SHIFT) | channel(IM_COL32_B_SHIFT) |
           channel(IM_COL32_A_SHIFT);
}

inline Color hsv(float h, float s, float v, float alpha = 1.0f) {
    float r = 0.0f, g = 0.0f, b = 0.0f;
    ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
    return { r, g, b, alpha };
}

namespace esp {
inline constexpr Color kBg = rgb(0, 0, 0, 190);
inline constexpr Color kRank = rgb(255, 200, 60);
inline constexpr Color kNick = rgb(240, 240, 240);
inline constexpr Color kSeparator = rgb(150, 150, 150);
inline constexpr Color kEquip = rgb(205, 205, 205);
inline constexpr Color kEnchant = rgb(178, 132, 255);
inline constexpr Color kHealthLow = rgb(255, 60, 60);
inline constexpr Color kHealthFull = rgb(40, 220, 60);
}

namespace debug {
inline constexpr Color kWindow = { 0.07f, 0.08f, 0.12f, 0.96f };
inline constexpr Color kChild = { 0.09f, 0.10f, 0.15f };
inline constexpr Color kBorder = { 0.35f, 0.45f, 1.00f, 0.35f };
inline constexpr Color kFrame = { 0.13f, 0.15f, 0.22f };
inline constexpr Color kFrameHover = { 0.18f, 0.21f, 0.31f };
inline constexpr Color kFrameActive = { 0.22f, 0.27f, 0.40f };
inline constexpr Color kTitle = { 0.10f, 0.12f, 0.20f };
inline constexpr Color kTitleActive = { 0.16f, 0.22f, 0.45f };
inline constexpr Color kGrab = { 0.45f, 0.65f, 1.00f };
inline constexpr Color kGrabActive = { 0.60f, 0.75f, 1.00f };
inline constexpr Color kButton = { 0.20f, 0.30f, 0.65f };
inline constexpr Color kButtonHover = { 0.28f, 0.40f, 0.80f };
inline constexpr Color kButtonActive = { 0.35f, 0.50f, 0.95f };
inline constexpr Color kOk = { 0.40f, 1.00f, 0.50f };
inline constexpr Color kWarn = { 1.00f, 0.60f, 0.30f };
inline constexpr Color kBad = { 1.00f, 0.40f, 0.40f };
inline constexpr Color kMiss = { 1.00f, 0.50f, 0.40f };
inline constexpr Color kOff = { 0.70f, 0.70f, 0.70f };
inline constexpr Color kMuted = { 0.60f, 0.60f, 0.60f };
}

namespace skin {
inline constexpr Color kHair = rgb(47, 32, 13);
inline constexpr Color kHairDark = rgb(36, 24, 8);
inline constexpr Color kSkin = rgb(184, 135, 108);
inline constexpr Color kSkinDark = rgb(165, 117, 92);
inline constexpr Color kEyeWhite = rgb(255, 255, 255);
inline constexpr Color kEye = rgb(82, 61, 137);
inline constexpr Color kNose = rgb(134, 84, 62);
inline constexpr Color kMouth = rgb(106, 64, 48);
}

}
