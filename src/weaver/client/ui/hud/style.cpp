#include "client/ui/hud/style.hpp"

#include "client/render/icon_font.hpp"
#include "client/render/ttf_font.hpp"

#include "client/ui/menu/widgets.hpp"
#include "util/logger/loggerUtil.hpp"

#include "imgui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>

namespace weaver::hud::style {
namespace {

constexpr const char* kFont = ttf::kUiFont;
constexpr float kBaseSize = 13.0f;
constexpr int kSteps = (int)Size::Count;
constexpr float kBody[kSteps] = { 11.0f, 13.0f, 16.0f, 20.0f };
constexpr float kChipText[kSteps] = { 10.0f, 11.0f, 13.0f, 16.0f };
constexpr float kEffectIcon[kSteps] = { 13.0f, 18.0f, 22.0f, 27.0f };

constexpr const char* kIconGlyph[(int)Icon::Count] = {
    iconfont::kMoon, iconfont::kUser, iconfont::kBolt, iconfont::kClock,
    iconfont::kGlobe, iconfont::kKeyboard, iconfont::kHeart, iconfont::kFlask,
};

Metrics g_metrics[kSteps];

int sizePx(float base, float dpi) { return std::max(6, (int)std::lround(base * dpi)); }

}

float Metrics::px(float v) const { return std::round(v * scale); }

void loadAssets(ImGuiIO& io, float dpi) {
    if (!(dpi >= 0.5f && dpi <= 4.0f)) dpi = 1.0f;

    const bool titleFace = ttf::has(ttf::kTitleFont);
    int fonts = 0, icons = 0, sprites = 0;
    for (int s = 0; s < kSteps; ++s) {
        Metrics& m = g_metrics[s];
        const int bodyPx = sizePx(kBody[s], dpi);
        const int chipPx = sizePx(kChipText[s], dpi);

        m.body = ttf::add(io, kFont, (float)bodyPx);
        const float plainPx=(float)sizePx(kBody[s]+3.f,dpi);
        ImFontConfig plain;plain.SizePixels=plainPx;plain.PixelSnapH=true;
        m.plain=ttf::add(io,"tahoma",plainPx);
        if(!m.plain)m.plain=io.Fonts->AddFontDefault(&plain);
        m.title = titleFace ? ttf::add(io, ttf::kTitleFont, (float)bodyPx) : m.body;
        m.chip = chipPx == bodyPx ? m.body : ttf::add(io, kFont, (float)chipPx);
        if (!m.title) m.title = m.body;
        if (!m.chip) m.chip = m.body;
        if (m.body) ++fonts;

        m.step = s;
        m.scale = (float)bodyPx / kBaseSize;
        m.icon = (float)bodyPx;
        m.effectIcon = (float)sizePx(kEffectIcon[s], dpi);
        m.icons = ttf::add(io, iconfont::kFont, (float)bodyPx);
        if (m.icons) ++icons;
        // Status has textual RustMe metrics instead of potion textures.
    }
    LOG_INFO("hud: шрифтов {}/{}, иконок {}/{}, спрайтов эффектов {} (dpi x{})", fonts, kSteps,
             icons, kSteps, sprites, dpi);
}

void bake(ImGuiIO&) {}

const Metrics& metrics(Size s) {
    const int k = (int)s;
    return g_metrics[(k >= 0 && k < kSteps) ? k : (int)Size::M];
}

ImFont* fontOr(ImFont* f) { return f ? f : ImGui::GetFont(); }

void approach(float& v, float target, float speed, float dt) {
    clickgui::ui::approach(v, target, speed, dt);
}

float textWidth(ImFont* f, const char* s) {
    f = fontOr(f);
    if (!f || !s || !s[0]) return 0.0f;
    return std::ceil(f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, s).x);
}

float baseline(ImFont* f, float y, float h) {
    f = fontOr(f);
    if (!f) return std::floor(y + h * 0.5f);
    const ImFontGlyph* cap = f->FindGlyph((ImWchar)'H');
    const float mid = cap ? (cap->Y0 + cap->Y1) * 0.5f : (f->Ascent - f->Descent) * 0.5f;
    return std::floor(y + h * 0.5f - mid + f->Ascent + 0.5f);
}

void text(ImDrawList* dl, ImFont* f, float x, float base, ImU32 c, const char* s) {
    f = fontOr(f);
    if (!dl || !f || !s || !s[0]) return;
    dl->AddText(f, f->FontSize, ImVec2(std::floor(x + 0.5f), std::floor(base - f->Ascent + 0.5f)),
                c, s);
}

void gradientV(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 top, ImU32 bottom) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    const int first = dl->VtxBuffer.Size;
    dl->AddRectFilled(p0, p1, top, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, first, dl->VtxBuffer.Size, p0,
                                                  ImVec2(p0.x, p1.y), top, bottom);
}

void gradientH(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 left, ImU32 right) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    const int first = dl->VtxBuffer.Size;
    dl->AddRectFilled(p0, p1, left, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, first, dl->VtxBuffer.Size, p0,
                                                  ImVec2(p1.x, p0.y), left, right);
}

void shadow(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float spread, float alpha) {
    clickgui::ui::glow(dl, p0, p1, rounding, spread, color::fade(col().shadow, alpha));
}

void panel(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float alpha) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    dl->AddRectFilled(p0, p1, color::fade(col().panel, alpha), rounding);
    dl->AddRect(ImVec2(p0.x + 0.5f, p0.y + 0.5f), ImVec2(p1.x - 0.5f, p1.y - 0.5f),
                color::fade(col().panelEdge, alpha), rounding, 0, 1.0f);
}

void chip(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 c) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    dl->AddRectFilled(p0, p1, c, rounding);
}

void accentFill(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float alpha) {
    if (!dl) return;
    if (!col().gradient) {
        dl->AddRectFilled(p0, p1, color::fade(col().accent, alpha), rounding);
        return;
    }
    gradientH(dl, p0, p1, rounding, color::fade(col().accent, alpha),
              color::fade(col().accentAlt, alpha));
}

void icon(ImDrawList* dl, const Metrics& m, Icon i, ImVec2 p0, ImVec2 p1, ImU32 c) {
    const int k = (int)i;
    if (!dl || k < 0 || k >= (int)Icon::Count) return;
    ttf::drawGlyph(dl, m.icons, kIconGlyph[k], ImVec2((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f), c);
}

float headerWidth(const Metrics& m, const char* title) {
    return m.px(kPad) + textWidth(m.title, title) + m.px(kPad) + m.px(kHeaderBox) + m.px(kPad);
}

void header(ImDrawList* dl, ImVec2 p0, float w, const char* title, Icon i, const Metrics& m,
            float alpha) {
    const float pad = m.px(kPad);
    const float h = m.px(kHeaderH);
    const float box = m.px(kHeaderBox);
    text(dl, m.title, p0.x + pad, baseline(m.title, p0.y, h), color::fade(col().text, alpha), title);

    const ImVec2 b0(std::floor(p0.x + w - pad - box), std::floor(p0.y + (h - box) * 0.5f));
    const ImVec2 b1(b0.x + box, b0.y + box);
    chip(dl, b0, b1, m.px(kChipRounding), color::fade(col().chip, alpha));
    icon(dl, m, i, b0, b1, color::fade(col().accent, alpha));
}

namespace nl {

float barWidth(const Metrics& m, const char* title) {
    return m.px(kPad) * 2.0f + m.icon + m.px(kIconGap) + textWidth(m.title, title);
}

void accentBand(ImDrawList* dl, ImVec2 b0, ImVec2 b1, float rounding, float y0, float y1,
                float alpha) {
    if (!dl || !(y1 > y0)) return;
    dl->PushClipRect(ImVec2(b0.x, y0), ImVec2(b1.x, y1), true);
    gradientH(dl, b0, b1, rounding, color::fade(col().accent, alpha),
              color::fade(col().accentAlt, alpha));
    dl->PopClipRect();
}

void plate(ImDrawList* dl, ImVec2 p0, ImVec2 p1, const Metrics& m, float alpha) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    const float round = m.px(kRounding);
    clickgui::ui::glow(dl, p0, p1, round, m.px(kShadowSpread), color::fade(col().shadow, alpha));
    gradientV(dl, p0, p1, round, color::fade(col().panelTop, alpha),
              color::fade(col().panelBottom, alpha));
    dl->AddRect(ImVec2(p0.x + 0.5f, p0.y + 0.5f), ImVec2(p1.x - 0.5f, p1.y - 0.5f),
                color::fade(col().outline, alpha), round, 0, 1.0f);
}

void bar(ImDrawList* dl, ImVec2 p0, float w, const char* title, Icon i, const Metrics& m,
         float alpha) {
    if (!dl || !(w > 0.0f)) return;
    const float h = m.px(kBarH);
    const float pad = m.px(kPad);
    const ImVec2 b0(std::floor(p0.x), std::floor(p0.y));
    const ImVec2 b1(b0.x + w, b0.y + h);

    plate(dl, b0, b1, m, alpha);
    accentBand(dl, b0, b1, m.px(kRounding), b1.y - m.px(kEdgeH), b1.y, alpha);

    icon(dl, m, i, ImVec2(b0.x + pad, b0.y), ImVec2(b0.x + pad + m.icon, b1.y),
         color::fade(theme::accent(0.0f), alpha));
    text(dl, m.title, b0.x + pad + m.icon + m.px(kIconGap), baseline(m.title, b0.y, h),
         color::fade(col().title, alpha), title);
}

}

}
