#pragma once

#include "util/color/colorUtil.hpp"
#include "util/color/themeUtil.hpp"

#include "imgui.h"

#include <functional>
#include <vector>

namespace lunaris::clickgui::ui {

inline const theme::Palette& col() { return theme::p(); }

inline constexpr float kHoverTime = 0.08f;
inline constexpr float kToggleTime = 0.12f;
inline constexpr float kOpenTime = 0.14f;

struct Fonts {
    ImFont* header = nullptr;
    ImFont* module = nullptr;
    ImFont* moduleGlow = nullptr;
    ImFont* label = nullptr;
    ImFont* small = nullptr;
};

struct Frame {
    float dpi = 1.0f;
    float dt = 0.0f;
    Fonts fonts;
    ImFont* chevron = nullptr;
};

float& anim(const void* key, int index, float def = 0.0f);
void approach(float& v, float target, float speed, float dt);
float tween(float& progress, bool on, float duration, float dt);

float textY(const ImFont* font, float y, float h);

void glow(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float spread, ImU32 col);

void gradientRect(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 left, ImU32 right);

inline color::Color accentA() { return col().accent; }
inline color::Color accentB() { return col().gradient ? col().accentAlt : col().accent; }

float chevronSize(const Frame& f, float min);
void chevron(ImDrawList* dl, const Frame& f, ImVec2 center, float t, ImU32 col);

void tooltip(const Frame& f, const char* text);

void collapsible(float t, float& height, const std::function<void()>& body);

bool checkbox(const Frame& f, float w, const char* label, bool* v, const void* key);

bool slider(const Frame& f, float w, const char* label, float* v, float lo, float hi,
            const char* fmt, bool integer, const void* key);

bool dropdown(const Frame& f, float w, const char* label, const char* value, float openT,
              const void* key);

void chips(const Frame& f, float w, const std::vector<const char*>& options,
           const std::function<bool(int)>& isOn, const std::function<void(int)>& onClick,
           const void* key);

}
