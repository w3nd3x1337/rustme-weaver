#pragma once

struct ImDrawList;
struct ImFont;
struct ImGuiIO;
struct ImVec2;

namespace lunaris::ttf {

inline constexpr const char* kUiFont = "Cabin-Italic-TTF";
inline constexpr const char* kTitleFont = kUiFont;

struct Style {
    bool bold = false;
    float glow = 0.0f;
};

bool has(const char* name);

void begin();

ImFont* add(ImGuiIO& io, const char* name, float px, Style style = {});

ImFont* at(ImFont* font, float px);

bool dirty();

void addRequested(ImGuiIO& io);

void bake(ImGuiIO& io);

void drawGlyph(ImDrawList* dl, ImFont* font, const char* glyph, const ImVec2& center, unsigned int col,
               float angle = 0.0f);

const char* faceName(const ImFont* font);

void release();

}
