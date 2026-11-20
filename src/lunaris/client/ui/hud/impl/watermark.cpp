#include "client/render/layers.hpp"
#include "client/ui/hud/impl/watermark.hpp"

#include "client/ui/hud/drag.hpp"
#include "client/ui/hud/style.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace lunaris::hud::watermark {
namespace {

using style::col;

constexpr float kPillH = 23.0f;
constexpr float kPillRound = 7.0f;
constexpr float kGap = 5.0f;
constexpr float kPadX = 8.0f;
constexpr float kIconGap = 6.0f;
constexpr int kMaxPills = 4;

struct Pill {
    style::Icon icon = style::Icon::User;
    char text[64] = "";
    float w = 0.0f;
};

struct Row {
    Pill pill[kMaxPills];
    int count = 0;
};

void add(Row& r, style::Icon icon, const char* fmt, ...) {
    if (r.count >= kMaxPills) return;
    Pill& p = r.pill[r.count];
    va_list args;
    va_start(args, fmt);
    vsnprintf(p.text, sizeof(p.text), fmt, args);
    va_end(args);
    if (!p.text[0]) return;
    p.icon = icon;
    ++r.count;
}

float measure(Row& r, const style::Metrics& m) {
    const float padX = m.px(kPadX);
    const float iconGap = m.px(kIconGap);
    const float gap = m.px(kGap);
    float total = 0.0f;
    for (int i = 0; i < r.count; ++i) {
        Pill& p = r.pill[i];
        p.w = padX + m.icon + iconGap + style::textWidth(m.body, p.text) + padX;
        total += p.w + (i ? gap : 0.0f);
    }
    return total;
}

void drawRow(ImDrawList* dl, const Row& r, ImVec2 at, const style::Metrics& m) {
    const float h = m.px(kPillH);
    const float round = m.px(kPillRound);
    const float padX = m.px(kPadX);
    const float iconGap = m.px(kIconGap);
    const float gap = m.px(kGap);
    const float base = style::baseline(m.body, at.y, h);
    float x = at.x;
    for (int i = 0; i < r.count; ++i) {
        const Pill& p = r.pill[i];
        const ImVec2 p0(x, at.y), p1(x + p.w, at.y + h);
        style::shadow(dl, p0, p1, round, m.px(style::kShadowSpread), 0.75f);
        style::panel(dl, p0, p1, round, 1.0f);
        style::icon(dl, m, p.icon, ImVec2(p0.x + padX, p0.y), ImVec2(p0.x + padX + m.icon, p1.y),
                    col().accent);
        style::text(dl, m.body, p0.x + padX + m.icon + iconGap, base, col().text, p.text);
        x += p.w + gap;
    }
}

}

void draw(float dpi, const style::Metrics& m, const Data& d, bool canDrag, ImVec2& posPx,
          HudDrag& drag) {
    if (!(dpi >= 0.5f && dpi <= 4.0f)) dpi = 1.0f;

    Row top{}, bottom{};
    if (d.showUser) add(top, style::Icon::User, "%s", d.user && d.user[0] ? d.user : "weaver");
    if (d.showFps) add(top, style::Icon::Fps, "%dfps", std::clamp(d.fps, 0, 9999));
    if (d.showTime) {
        const int s = std::max(0, d.seconds);
        if (s >= 3600)
            add(top, style::Icon::Clock, "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
        else
            add(top, style::Icon::Clock, "%d:%02d", s / 60, s % 60);
    }
    if (d.showServer)
        add(bottom, style::Icon::Globe, "%s", d.server && d.server[0] ? d.server : "local");

    const float h = m.px(kPillH);
    const float gap = m.px(kGap);
    const float round = m.px(kPillRound);
    const float logoW = h;
    const float topW = logoW + (top.count ? gap + measure(top, m) : 0.0f);
    const float bottomW = bottom.count ? measure(bottom, m) : 0.0f;

    const ImVec2 p0(std::floor(posPx.x * dpi), std::floor(posPx.y * dpi));
    const ImVec2 p1(p0.x + std::max(topW, bottomW), p0.y + h + (bottom.count ? gap + h : 0.0f));

    ImDrawList* dl = client_gui::draw_layer(client_gui::Layer::Hud);
    const ImVec2 logo1(p0.x + logoW, p0.y + h);
    style::shadow(dl, p0, logo1, round, m.px(style::kShadowSpread), 0.9f);
    style::accentFill(dl, p0, logo1, round, 1.0f);
    style::icon(dl, m, style::Icon::Moon, p0, logo1, col().onAccent);

    drawRow(dl, top, ImVec2(p0.x + logoW + gap, p0.y), m);
    if (bottom.count) drawRow(dl, bottom, ImVec2(p0.x, p0.y + h + gap), m);

    drag.update(p0, p1, canDrag, dpi, posPx);
}

}
