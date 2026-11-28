#include "util/color/themeUtil.hpp"

#include <algorithm>

namespace weaver::theme {
namespace {

using color::Color;
using color::rgb;

struct Def {
    const char* name;
    bool gradient;
    Color a;
    Color b;
};

constexpr Def kThemes[] = {
    { "weaver", false, rgb(244, 170, 220), rgb(244, 170, 220) },
    { "Azure", false, rgb(56, 120, 255), rgb(56, 120, 255) },
    { "Violet", false, rgb(155, 107, 255), rgb(155, 107, 255) },
    { "Mint", false, rgb(86, 226, 180), rgb(86, 226, 180) },
    { "Amber", false, rgb(255, 183, 77), rgb(255, 183, 77) },
    { "Crimson", false, rgb(255, 92, 108), rgb(255, 92, 108) },
    { "Cyan", false, rgb(72, 208, 255), rgb(72, 208, 255) },
    { "Lime", false, rgb(168, 230, 90), rgb(168, 230, 90) },

    { "Sunset", true, rgb(255, 126, 95), rgb(255, 196, 120) },
    { "Aurora", true, rgb(72, 219, 251), rgb(155, 107, 255) },
    { "Neon", true, rgb(255, 66, 168), rgb(94, 114, 255) },
    { "Ocean", true, rgb(46, 196, 255), rgb(60, 116, 240) },
    { "Candy", true, rgb(255, 154, 230), rgb(120, 199, 255) },
    { "Toxic", true, rgb(168, 255, 120), rgb(0, 214, 180) },
    { "Ember", true, rgb(255, 88, 88), rgb(255, 190, 80) },
    { "Frost", true, rgb(140, 220, 255), rgb(200, 180, 255) },
};

constexpr int kCount = (int)(sizeof(kThemes) / sizeof(kThemes[0]));

constexpr Color kBlack = rgb(0, 0, 0);
constexpr Color kWhite = rgb(255, 255, 255);
constexpr Color kInk = rgb(9, 9, 12);

Color lighten(const Color& c, float k) { return c.mix(kWhite, k).withAlpha(c.a); }
Color darken(const Color& c, float k) { return c.mix(kBlack, k).withAlpha(c.a); }

float luminance(const Color& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

Palette build(const Def& d) {
    const Color base = kInk.mix(d.a, 0.05f);
    Palette p;
    p.gradient = d.gradient;
    p.accent = d.a;
    p.accentAlt = d.gradient ? d.b : darken(d.a, 0.18f);
    p.panel = base.withAlpha(0.93f);
    p.panelTop = lighten(base, 0.06f).withAlpha(0.95f);
    p.panelBottom = darken(base, 0.30f).withAlpha(0.95f);
    p.panelEdge = kWhite.withAlpha(0.08f);
    p.outline = kBlack.withAlpha(0.82f);
    p.row = lighten(base, 0.07f).withAlpha(0.96f);
    p.chip = lighten(base, 0.13f);
    p.chipHover = lighten(base, 0.18f);
    p.hover = lighten(base, 0.08f);
    p.track = lighten(base, 0.16f);
    p.boxBorder = lighten(base, 0.30f);
    p.separator = kWhite.withAlpha(0.10f);
    p.title = kWhite.mix(d.a, 0.05f);
    p.text = rgb(232, 232, 238).mix(d.a, 0.08f);
    p.dim = p.text.mix(base, 0.45f);
    p.onAccent = luminance(d.a) > 0.55f ? darken(base, 0.35f).withAlpha(1.0f) : kWhite;
    p.danger = rgb(240, 112, 122);
    p.good = rgb(126, 218, 150);
    p.warn = rgb(236, 128, 36);
    p.shadow = kBlack.withAlpha(0.47f);
    p.white = kWhite;
    return p;
}

int g_current = 0;
Palette g_palette = build(kThemes[0]);

}

int count() { return kCount; }

int current() { return g_current; }

void set(int index) {
    if (index < 0 || index >= kCount || index == g_current) return;
    g_current = index;
    g_palette = build(kThemes[index]);
}

const char* name(int index) {
    return (index >= 0 && index < kCount) ? kThemes[index].name : "";
}

bool gradient(int index) { return index >= 0 && index < kCount && kThemes[index].gradient; }

Color accentA(int index) { return (index >= 0 && index < kCount) ? kThemes[index].a : kWhite; }

Color accentB(int index) { return (index >= 0 && index < kCount) ? kThemes[index].b : kWhite; }

const Palette& p() { return g_palette; }
void set_accent(ImU32 value) {
    auto c=ImGui::ColorConvertU32ToFloat4(value);
    Color accent{c.x,c.y,c.z,1};
    if(g_palette.accent.u32()==accent.u32())return;
    g_palette=build(Def{"GUI",false,accent,accent});
}

Color accent(float t) {
    return g_palette.gradient ? g_palette.accent.mix(g_palette.accentAlt, std::clamp(t, 0.0f, 1.0f))
                              : g_palette.accent;
}

}
