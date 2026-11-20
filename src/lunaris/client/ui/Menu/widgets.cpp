#include "client/ui/Menu/widgets.hpp"

#include "client/render/icon_font.hpp"
#include "client/render/ttf_font.hpp"

#include "imgui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace lunaris::clickgui::ui {
namespace {

constexpr float kPi = 3.14159265f;

std::unordered_map<std::uint64_t, float>& animStore() {
    static std::unordered_map<std::uint64_t, float> s;
    return s;
}

float snap(float v, float dpi) { return std::round(v * dpi); }

ImFont* fontOr(ImFont* f) { return f ? f : ImGui::GetFont(); }

void text(ImDrawList* dl, ImFont* font, ImVec2 pos, ImU32 c, const char* s) {
    font = fontOr(font);
    dl->AddText(font, font->FontSize, ImVec2(std::floor(pos.x), std::floor(pos.y)), c, s);
}

float textW(ImFont* font, const char* s) {
    font = fontOr(font);
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, s).x;
}

int precision(const char* fmt, int def) {
    const char* p = fmt ? strchr(fmt, '%') : nullptr;
    while (p && p[1] == '%') p = strchr(p + 2, '%');
    if (!p) return def;
    ++p;
    while (*p && strchr("-+ #0", *p)) ++p;
    while (*p >= '0' && *p <= '9') ++p;
    if (*p != '.') return def;
    ++p;
    int n = 0;
    while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
    return std::min(n, 6);
}

void compact(char* buf, size_t n, float v) {
    snprintf(buf, n, "%.2f", v);
    char* dot = strchr(buf, '.');
    if (!dot) return;
    char* end = buf + strlen(buf) - 1;
    while (end > dot && *end == '0') *end-- = '\0';
    if (end == dot) *end = '\0';
}

}

float& anim(const void* key, int index, float def) {
    const std::uint64_t k = ((std::uint64_t)(std::uintptr_t)key << 8) | (std::uint64_t)(index & 0xFF);
    return animStore().try_emplace(k, def).first->second;
}

void approach(float& v, float target, float speed, float dt) {
    const float k = 1.0f - std::exp(-speed * std::clamp(dt, 0.0f, 0.1f));
    v += (target - v) * k;
    if (std::fabs(target - v) < 0.002f) v = target;
}

float tween(float& p, bool on, float duration, float dt) {
    const float step = duration > 0.0f ? std::clamp(dt, 0.0f, 0.1f) / duration : 1.0f;
    p = on ? std::min(1.0f, p + step) : std::max(0.0f, p - step);
    return p * p * (3.0f - 2.0f * p);
}

float textY(const ImFont* font, float y, float h) {
    const float size = font ? font->FontSize : ImGui::GetFontSize();
    return std::floor(y + h * 0.5f - size * 0.62f + 0.5f);
}

void glow(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, float spread, ImU32 c) {
    const float a0 = (float)((c >> IM_COL32_A_SHIFT) & 0xFF);
    if (!dl || a0 < 1.0f || !(spread > 0.0f) || !(p1.x > p0.x) || !(p1.y > p0.y)) return;

    constexpr int kRings = 8;
    constexpr int kArc = 5;
    const int perCorner = kArc + 1;
    const int loop = perCorner * 4;
    rounding = std::clamp(rounding, 0.0f, std::min(p1.x - p0.x, p1.y - p0.y) * 0.5f);
    const ImVec2 corner[4] = { ImVec2(p1.x - rounding, p1.y - rounding),
                               ImVec2(p0.x + rounding, p1.y - rounding),
                               ImVec2(p0.x + rounding, p0.y + rounding),
                               ImVec2(p1.x - rounding, p0.y + rounding) };
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    const ImU32 rgb = c & ~IM_COL32_A_MASK;

    dl->PrimReserve(loop * 3 + kRings * loop * 6, 1 + (kRings + 1) * loop);
    const unsigned base = dl->_VtxCurrentIdx;
    dl->PrimWriteVtx(ImVec2((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f), uv, c);
    for (int r = 0; r <= kRings; ++r) {
        const float t = (float)r / (float)kRings;
        const float k = std::exp(-3.2f * t * t) * (1.0f - t);
        const ImU32 rc = rgb | ((ImU32)(a0 * k + 0.5f) << IM_COL32_A_SHIFT);
        const float rad = rounding + spread * t;
        for (int q = 0; q < 4; ++q)
            for (int s = 0; s < perCorner; ++s) {
                const float ang = kPi * 0.5f * ((float)q + (float)s / (float)kArc);
                dl->PrimWriteVtx(ImVec2(corner[q].x + std::cos(ang) * rad,
                                        corner[q].y + std::sin(ang) * rad),
                                 uv, rc);
            }
    }
    for (int i = 0; i < loop; ++i) {
        dl->PrimWriteIdx((ImDrawIdx)base);
        dl->PrimWriteIdx((ImDrawIdx)(base + 1 + i));
        dl->PrimWriteIdx((ImDrawIdx)(base + 1 + (i + 1) % loop));
    }
    for (int r = 0; r < kRings; ++r)
        for (int i = 0; i < loop; ++i) {
            const unsigned i0 = base + 1 + r * loop + i;
            const unsigned i1 = base + 1 + r * loop + (i + 1) % loop;
            dl->PrimWriteIdx((ImDrawIdx)i0);
            dl->PrimWriteIdx((ImDrawIdx)(i0 + loop));
            dl->PrimWriteIdx((ImDrawIdx)(i1 + loop));
            dl->PrimWriteIdx((ImDrawIdx)i0);
            dl->PrimWriteIdx((ImDrawIdx)(i1 + loop));
            dl->PrimWriteIdx((ImDrawIdx)i1);
        }
}

void gradientRect(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding, ImU32 left, ImU32 right) {
    if (!dl || !(p1.x > p0.x) || !(p1.y > p0.y)) return;
    if (left == right) {
        dl->AddRectFilled(p0, p1, left, rounding);
        return;
    }
    const int first = dl->VtxBuffer.Size;
    dl->AddRectFilled(p0, p1, left, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, first, dl->VtxBuffer.Size, p0,
                                                  ImVec2(p1.x, p0.y), left, right);
}

float chevronSize(const Frame& f, float min) {
    return f.chevron ? std::max(f.chevron->FontSize, min) : min;
}

void chevron(ImDrawList* dl, const Frame& f, ImVec2 center, float t, ImU32 c) {
    if (f.chevron) {
        if (t >= 0.999f) ttf::drawGlyph(dl, f.chevron, iconfont::kOpen1, center, c);
        else ttf::drawGlyph(dl, f.chevron, iconfont::kOpen, center, c, t * kPi);
        return;
    }
    const float h = 3.5f * f.dpi, cs = std::cos(t * kPi), sn = std::sin(t * kPi);
    auto pt = [&](float x, float y) { return ImVec2(center.x + x * cs - y * sn, center.y + x * sn + y * cs); };
    dl->PathLineTo(pt(-h, -h * 0.5f));
    dl->PathLineTo(pt(0.0f, h * 0.5f));
    dl->PathLineTo(pt(h, -h * 0.5f));
    dl->PathStroke(c, 0, 1.6f * f.dpi);
}

void tooltip(const Frame& f, const char* text) {
    if (!text || !*text) return;
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay)) return;
    ImGui::PushFont(fontOr(f.fonts.label));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, col().panel);
    ImGui::PushStyleColor(ImGuiCol_Border, col().separator);
    ImGui::PushStyleColor(ImGuiCol_Text, col().text);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f * f.dpi);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f * f.dpi, 7.0f * f.dpi));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
    if (ImGui::BeginTooltip()) {
        ImGui::PushTextWrapPos(260.0f * f.dpi);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(3);
    ImGui::PopFont();
}

void collapsible(float t, float& height, const std::function<void()>& body) {
    if (t <= 0.001f) return;
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float maxYBefore = win->DC.CursorMaxPos.y;
    const bool clip = t < 0.999f;
    if (clip) {
        const float right = start.x + std::max(ImGui::GetContentRegionAvail().x, 1.0f);
        ImGui::PushClipRect(start, ImVec2(right, start.y + height * t), true);
    }
    ImGui::BeginGroup();
    body();
    ImGui::EndGroup();
    if (clip) ImGui::PopClipRect();
    height = ImGui::GetItemRectSize().y;
    if (clip) {
        const float bottom = start.y + std::floor(height * t);
        win->DC.CursorMaxPos.y = std::max(maxYBefore, bottom);
        ImGui::SetCursorScreenPos(ImVec2(start.x, bottom));
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
    }
}

bool checkbox(const Frame& f, float w, const char* label, bool* v, const void* key) {
    if (!v) return false;
    const float dpi = f.dpi;
    const float h = snap(28.0f, dpi), pad = snap(14.0f, dpi), box = snap(16.0f, dpi);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##check", ImVec2(w, h));
    if (clicked) *v = !*v;
    const bool hovered = ImGui::IsItemHovered();

    const float t = tween(anim(key, 0, *v ? 1.0f : 0.0f), *v, kToggleTime, f.dt);
    const float hv = tween(anim(key, 1), hovered, kHoverTime, f.dt);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = fontOr(f.fonts.label);
    text(dl, font, ImVec2(p0.x + pad, textY(font, p0.y, h)), col().text, label);

    const ImVec2 b0(p0.x + w - pad - box, std::floor(p0.y + (h - box) * 0.5f));
    const ImVec2 b1(b0.x + box, b0.y + box);
    const float rounding = 4.5f * dpi;
    if (t > 0.01f)
        glow(dl, b0, b1, rounding, 11.0f * dpi, fade(col().accent, (0.45f + 0.15f * hv) * t));
    gradientRect(dl, b0, b1, rounding, mix(col().chip, accentA(), t),
                 mix(col().chip, accentB(), t));
    if (t < 0.99f)
        dl->AddRect(b0, b1, fade(mix(col().boxBorder, col().accent, hv * 0.6f), 1.0f - t), rounding,
                    0, 1.2f * dpi);
    if (t > 0.02f) {
        const ImVec2 a(b0.x + box * 0.26f, b0.y + box * 0.53f);
        const ImVec2 m(b0.x + box * 0.43f, b0.y + box * 0.70f);
        const ImVec2 c(b0.x + box * 0.75f, b0.y + box * 0.33f);
        const float l1 = std::hypot(m.x - a.x, m.y - a.y), l2 = std::hypot(c.x - m.x, c.y - m.y);
        const float len = (l1 + l2) * std::min(1.0f, t * 1.15f);
        dl->PathLineTo(a);
        if (len <= l1) {
            dl->PathLineTo(ImVec2(a.x + (m.x - a.x) * len / l1, a.y + (m.y - a.y) * len / l1));
        } else {
            const float k = (len - l1) / l2;
            dl->PathLineTo(m);
            dl->PathLineTo(ImVec2(m.x + (c.x - m.x) * k, m.y + (c.y - m.y) * k));
        }
        dl->PathStroke(fade(col().onAccent, std::min(1.0f, t * 1.5f)), 0, 1.8f * dpi);
    }
    return clicked;
}

bool slider(const Frame& f, float w, const char* label, float* v, float lo, float hi,
            const char* fmt, bool integer, const void* key) {
    if (!v || !(hi > lo)) return false;
    const float dpi = f.dpi;
    ImFont* labelFont = fontOr(f.fonts.label);
    ImFont* smallFont = fontOr(f.fonts.small);
    const float pad = snap(14.0f, dpi);
    const float labelY = snap(1.0f, dpi);
    const float trackY = labelY + labelFont->FontSize + snap(6.0f, dpi);
    const float trackH = std::max(4.0f, snap(5.0f, dpi));
    const float numY = trackY + trackH + snap(5.0f, dpi);
    const float h = numY + smallFont->FontSize + snap(6.0f, dpi);

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##slider", ImVec2(w, h));
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    const float x0 = p0.x + pad, x1 = p0.x + w - pad;

    bool changed = false;
    if (active) {
        const float frac = std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.0f, 1.0f);
        const float step = std::pow(10.0f, -(float)(integer ? 0 : precision(fmt, 2)));
        const float nv = std::clamp(std::round((lo + (hi - lo) * frac) / step) * step, lo, hi);
        if (nv != *v) {
            *v = nv;
            changed = true;
        }
    }
    const float target = std::clamp((*v - lo) / (hi - lo), 0.0f, 1.0f);
    float& shown = anim(key, 0, target);
    if (active) shown = target;
    else approach(shown, target, 40.0f, f.dt);
    const float hv = tween(anim(key, 1), hovered || active, kHoverTime, f.dt);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    text(dl, labelFont, ImVec2(x0, p0.y + labelY), col().text, label);

    const float ty = p0.y + trackY, r = trackH * 0.5f;
    dl->AddRectFilled(ImVec2(x0, ty), ImVec2(x1, ty + trackH), col().track, r);
    const float fx = x0 + (x1 - x0) * shown;
    if (fx - x0 >= 1.0f)
        gradientRect(dl, ImVec2(x0, ty), ImVec2(std::max(fx, x0 + trackH), ty + trackH), r,
                     accentA(), accentB());
    if (hv > 0.01f) {
        const ImVec2 c(fx, ty + r);
        const float kr = (4.0f + 1.5f * hv) * dpi;
        glow(dl, ImVec2(c.x - kr, c.y - kr), ImVec2(c.x + kr, c.y + kr), kr, 8.0f * dpi,
             fade(col().accent, 0.35f * hv));
        dl->AddCircleFilled(c, kr, fade(col().onAccent, hv), 20);
        dl->AddCircle(c, kr, fade(col().accent, hv), 20, 2.0f * dpi);
    }

    char value[48], lob[24], hib[24];
    snprintf(value, sizeof(value), fmt && *fmt ? fmt : "%.2f", integer ? std::round(*v) : *v);
    compact(lob, sizeof(lob), lo);
    compact(hib, sizeof(hib), hi);
    const float ny = p0.y + numY;
    text(dl, smallFont, ImVec2(x0, ny), col().dim, lob);
    text(dl, smallFont, ImVec2(x1 - textW(smallFont, hib), ny), col().dim, hib);
    text(dl, smallFont, ImVec2((x0 + x1 - textW(smallFont, value)) * 0.5f, ny), col().text, value);
    return changed;
}

bool dropdown(const Frame& f, float w, const char* label, const char* value, float openT,
              const void* key) {
    const float dpi = f.dpi;
    const float h = snap(28.0f, dpi), pad = snap(14.0f, dpi);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##dropdown", ImVec2(w, h));
    const float hv = tween(anim(key, 0), ImGui::IsItemHovered(), kHoverTime, f.dt);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = fontOr(f.fonts.label);
    text(dl, font, ImVec2(p0.x + pad, textY(font, p0.y, h)), col().text, label);

    const float cs = chevronSize(f, snap(10.0f, dpi));
    const float cx = std::floor(p0.x + w - pad - cs * 0.5f);
    chevron(dl, f, ImVec2(cx, std::floor(p0.y + h * 0.5f)), openT,
            mix(col().text, col().accent, hv * 0.5f));

    if (value && *value && openT < 0.99f) {
        ImFont* sf = fontOr(f.fonts.small);
        const float vw = textW(sf, value);
        const float right = cx - cs * 0.5f - snap(8.0f, dpi);
        const float left = p0.x + pad + textW(font, label) + snap(10.0f, dpi);
        if (right - vw >= left)
            text(dl, sf, ImVec2(right - vw, textY(sf, p0.y, h)), fade(col().dim, 1.0f - openT), value);
    }
    return clicked;
}

void chips(const Frame& f, float w, const std::vector<const char*>& options,
           const std::function<bool(int)>& isOn, const std::function<void(int)>& onClick,
           const void* key) {
    const float dpi = f.dpi;
    const float pad = snap(14.0f, dpi), gap = snap(5.0f, dpi), ch = snap(20.0f, dpi);
    const float padX = snap(8.0f, dpi), rounding = 5.0f * dpi;
    ImFont* font = fontOr(f.fonts.small);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    const ImVec2 start = ImGui::GetCursorScreenPos();
    const float left = start.x + pad, right = start.x + w - pad;
    float x = left, y = start.y + snap(2.0f, dpi);
    const int n = (int)std::min<size_t>(options.size(), 32);
    for (int k = 0; k < n; ++k) {
        const char* label = options[(size_t)k] ? options[(size_t)k] : "";
        const float tw = textW(font, label);
        const float cw = std::min(std::ceil(tw + padX * 2.0f), right - left);
        if (x > left && x + cw > right) {
            x = left;
            y += ch + gap;
        }
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        ImGui::PushID(k);
        if (ImGui::InvisibleButton("##chip", ImVec2(cw, ch))) onClick(k);
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        const bool on = isOn(k);
        const float t = tween(anim(key, 32 + k, on ? 1.0f : 0.0f), on, kToggleTime, f.dt);
        const float hv = tween(anim(key, 64 + k), hovered, kHoverTime, f.dt);

        const ImVec2 c0(x, y), c1(x + cw, y + ch);
        if (t > 0.01f) glow(dl, c0, c1, rounding, 7.0f * dpi, fade(col().accent, 0.32f * t));
        gradientRect(dl, c0, c1, rounding,
                     mix(mix(col().chip, col().chipHover, hv), accentA(), t),
                     mix(mix(col().chip, col().chipHover, hv), accentB(), t));
        text(dl, font, ImVec2(x + (cw - tw) * 0.5f, textY(font, y, ch)), mix(col().text, col().onAccent, t),
             label);
        x += cw + gap;
    }
    ImGui::SetCursorScreenPos(ImVec2(start.x, y + ch));
    ImGui::Dummy(ImVec2(w, snap(6.0f, dpi)));
}

}
