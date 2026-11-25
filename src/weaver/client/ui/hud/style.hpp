#pragma once

#include "util/color/colorUtil.hpp"
#include "util/color/themeUtil.hpp"

#include "imgui.h"

namespace weaver::hud::style {

inline const theme::Palette& col() { return theme::p(); }

inline constexpr float kRounding = 9.0f;
inline constexpr float kChipRounding = 6.0f;
inline constexpr float kShadowSpread = 12.0f;
inline constexpr float kPad = 9.0f;
inline constexpr float kHeaderH = 26.0f;
inline constexpr float kHeaderBox = 20.0f;

enum class Icon { Moon, User, Fps, Clock, Globe, Keyboard, Heart, Flask, Count };
enum class Size { S, M, L, XL, Count };

struct Metrics {
    int step = 0;
    float scale = 1.0f;
    ImFont* body = nullptr;
    ImFont* plain = nullptr;
    ImFont* title = nullptr;
    ImFont* chip = nullptr;
    float icon = 12.0f;
    float effectIcon = 18.0f;
    ImFont* icons = nullptr;

    float px(float v) const;
};

void loadAssets(ImGuiIO& io, float dpi);
void bake(ImGuiIO& io);
const Metrics& metrics(Size s);

ImFont* fontOr(ImFont* f);
void approach(float& v, float target, float speed, float dt);

float textWidth(ImFont* f, const char* s);
float baseline(ImFont* f, float y, float h);
void text(ImDrawList* dl, ImFont* f, float x, float baseline, ImU32 c, const char* s);

void gradientV(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 top, ImU32 bottom);
void gradientH(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 left, ImU32 right);

void shadow(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float spread, float alpha);
void panel(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float alpha);
void chip(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 c);
void accentFill(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float alpha);
void icon(ImDrawList* dl, const Metrics& m, Icon i, ImVec2 p0, ImVec2 p1, ImU32 c);

float headerWidth(const Metrics& m, const char* title);
void header(ImDrawList* dl, ImVec2 p0, float w, const char* title, Icon i, const Metrics& m,
            float alpha);

namespace nl {

using style::col;

inline constexpr float kRounding = 4.0f;
inline constexpr float kBarH = 22.0f;
inline constexpr float kPad = 8.0f;
inline constexpr float kIconGap = 6.0f;
inline constexpr float kBarGap = 4.0f;
inline constexpr float kGap = 4.0f;
inline constexpr float kEdgeH = 1.0f;
inline constexpr float kShadowSpread = 12.0f;

float barWidth(const Metrics& m, const char* title);
void plate(ImDrawList* dl, ImVec2 p0, ImVec2 p1, const Metrics& m, float alpha);
void bar(ImDrawList* dl, ImVec2 p0, float w, const char* title, Icon i, const Metrics& m,
         float alpha);
void accentBand(ImDrawList* dl, ImVec2 b0, ImVec2 b1, float rounding, float y0, float y1,
                float alpha);

}

}
