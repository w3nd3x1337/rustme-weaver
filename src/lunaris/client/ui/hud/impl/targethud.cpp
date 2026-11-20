#include "client/render/layers.hpp"
#include "client/ui/hud/impl/targethud.hpp"

#include "client/ui/hud/style.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lunaris::hud::targethud {
namespace {

using style::col;

constexpr float kPad = 9.0f;
constexpr float kBarW = 3.0f;
constexpr float kBarGap = 9.0f;
constexpr float kRowH = 20.0f;
constexpr float kRowGap = 2.0f;
constexpr float kIconGap = 7.0f;
constexpr float kDistGap = 8.0f;
constexpr float kHead = 38.0f;
constexpr float kHeadGap = 12.0f;
constexpr float kArmorH = 3.0f;
constexpr float kArmorGap = 7.0f;
constexpr float kMinWidth = 172.0f;

namespace face {
constexpr color::Color H = color::skin::kHair;
constexpr color::Color h = color::skin::kHairDark;
constexpr color::Color S = color::skin::kSkin;
constexpr color::Color s = color::skin::kSkinDark;
constexpr color::Color W = color::skin::kEyeWhite;
constexpr color::Color E = color::skin::kEye;
constexpr color::Color N = color::skin::kNose;
constexpr color::Color M = color::skin::kMouth;
constexpr color::Color kSteve[8][8] = {
    { H, H, H, H, H, H, H, H },
    { H, h, H, H, H, H, h, H },
    { H, S, S, S, S, S, S, H },
    { S, S, S, S, S, S, S, S },
    { S, W, E, S, S, E, W, S },
    { s, S, S, N, N, S, S, s },
    { S, S, M, M, M, M, S, S },
    { s, s, M, s, s, M, s, s },
};
}

struct Layout {
    float w = 0.0f;
    float h = 0.0f;
    float blockH = 0.0f;
    float textX = 0.0f;
    float box = 0.0f;
    float headX = 0.0f;
    float headY = 0.0f;
    float cell = 1.0f;
    int cells = 8;
    char hp[24] = "";
    char dist[24] = "";
};

Layout layout(const style::Metrics& m, const Data& d) {
    Layout l;
    if (d.hasHealth) snprintf(l.hp, sizeof(l.hp), d.wholeHealth ? "%.0f" : "%.1f", d.health);
    else snprintf(l.hp, sizeof(l.hp), "?");
    if (d.distance > 0.05f) snprintf(l.dist, sizeof(l.dist), "%.1fm", d.distance);

    const float pad = m.px(kPad);
    const float rowH = m.px(kRowH);
    l.box = rowH;
    const float rowsH = rowH * 2.0f + m.px(kRowGap);

    l.cells = d.head ? d.head->px : 8;
    l.cell = std::max(1.0f, std::floor(m.px(kHead) / (float)l.cells));
    const float headSize = l.cell * (float)l.cells;

    l.blockH = std::max(rowsH, headSize);
    l.textX = pad + m.px(kBarW) + m.px(kBarGap);

    const float nameW = l.box + m.px(kIconGap) + style::textWidth(m.title, d.name ? d.name : "");
    float infoW = l.box + m.px(kIconGap) + style::textWidth(m.body, l.hp);
    if (l.dist[0]) infoW += m.px(kDistGap) + style::textWidth(m.chip, l.dist);

    l.w = std::floor(std::max(m.px(kMinWidth),
                              l.textX + std::max(nameW, infoW) + m.px(kHeadGap) + headSize + pad));
    l.headX = l.w - pad - headSize;
    l.headY = pad + std::floor((l.blockH - headSize) * 0.5f);
    l.h = std::floor(pad + l.blockH + m.px(kArmorGap) + m.px(kArmorH) + pad);
    return l;
}

void drawHead(ImDrawList* dl, float x, float y, const Layout& l, const Data& d, float alpha) {
    const float c = l.cell;
    const int n = l.cells;
    const int skip = n >= 16 ? 2 : 1;
    auto corner = [&](int r, int k) {
        return (r < skip || r >= n - skip) && (k < skip || k >= n - skip);
    };
    if (!d.head) {
        for (int r = 0; r < 8; ++r)
            for (int k = 0; k < 8; ++k) {
                if (corner(r, k)) continue;
                dl->AddRectFilled(ImVec2(x + k * c, y + r * c),
                                  ImVec2(x + (k + 1) * c, y + (r + 1) * c),
                                  color::fade(face::kSteve[r][k], alpha));
            }
        return;
    }
    for (int layer = 0; layer < 2; ++layer) {
        const std::uint32_t* src = layer == 0 ? d.head->face : d.head->hat;
        for (int r = 0; r < n; ++r)
            for (int k = 0; k < n; ++k) {
                if (corner(r, k)) continue;
                const ImU32 c32 = (ImU32)src[r * n + k];
                if (((c32 >> IM_COL32_A_SHIFT) & 0xFF) == 0) continue;
                dl->AddRectFilled(ImVec2(x + k * c, y + r * c),
                                  ImVec2(x + (k + 1) * c, y + (r + 1) * c),
                                  color::fade(c32, alpha));
            }
    }
}

}

Size measure(const style::Metrics& m, const Data& d) {
    const Layout l = layout(m, d);
    return { l.w, l.h };
}

void draw(float x, float y, const style::Metrics& m, const Data& d, float hpFrac, float armorFrac,
          float alpha) {
    if (!(alpha > 0.004f)) return;
    alpha = std::min(alpha, 1.0f);

    const Layout l = layout(m, d);
    const ImVec2 p0(std::floor(x), std::floor(y));
    const ImVec2 p1(p0.x + l.w, p0.y + l.h);

    ImDrawList* dl = client_gui::draw_layer(client_gui::Layer::Hud);
    const float round = m.px(style::kRounding);
    style::shadow(dl, p0, p1, round, m.px(style::kShadowSpread), alpha * 0.85f);
    style::panel(dl, p0, p1, round, alpha);

    const float pad = m.px(kPad);
    const float barW = m.px(kBarW);
    const float hp = std::clamp(hpFrac, 0.0f, 1.0f);
    const ImU32 hpCol = color::mix(col().danger, col().accent, hp);
    const ImVec2 b0(p0.x + pad, p0.y + pad);
    const ImVec2 b1(b0.x + barW, p0.y + pad + l.blockH);
    style::chip(dl, b0, b1, barW * 0.5f, color::fade(col().chip, alpha));
    if (hp > 0.0f) {
        const float fill = std::floor(std::max(barW, (b1.y - b0.y) * hp));
        style::chip(dl, ImVec2(b0.x, b1.y - fill), b1, barW * 0.5f, color::fade(hpCol, alpha));
    }

    const float rowH = m.px(kRowH);
    const float iconGap = m.px(kIconGap);
    const float chipRound = m.px(style::kChipRounding);
    const float textX = p0.x + l.textX;
    const float nameY = std::floor(p0.y + pad + (l.blockH - rowH * 2.0f - m.px(kRowGap)) * 0.5f);
    const float infoY = nameY + rowH + m.px(kRowGap);

    style::chip(dl, ImVec2(textX, nameY), ImVec2(textX + l.box, nameY + rowH), chipRound,
                color::fade(col().row, alpha));
    style::icon(dl, m, style::Icon::User, ImVec2(textX, nameY), ImVec2(textX + l.box, nameY + rowH),
                color::fade(col().accent, alpha));
    style::text(dl, m.title, textX + l.box + iconGap, style::baseline(m.title, nameY, rowH),
                color::fade(col().text, alpha), d.name ? d.name : "");

    style::chip(dl, ImVec2(textX, infoY), ImVec2(textX + l.box, infoY + rowH), chipRound,
                color::fade(col().row, alpha));
    style::icon(dl, m, style::Icon::Heart, ImVec2(textX, infoY), ImVec2(textX + l.box, infoY + rowH),
                color::fade(hpCol, alpha));
    const float hpX = textX + l.box + iconGap;
    const float infoBase = style::baseline(m.body, infoY, rowH);
    style::text(dl, m.body, hpX, infoBase, color::fade(col().text, alpha), l.hp);
    if (l.dist[0])
        style::text(dl, m.chip, hpX + style::textWidth(m.body, l.hp) + m.px(kDistGap), infoBase,
                    color::fade(col().dim, alpha), l.dist);

    drawHead(dl, p0.x + l.headX, p0.y + l.headY, l, d, alpha);

    const float armorH = m.px(kArmorH);
    const float top = std::floor(p0.y + pad + l.blockH + m.px(kArmorGap));
    const ImVec2 a0(p0.x + pad, top), a1(p1.x - pad, top + armorH);
    style::chip(dl, a0, a1, armorH * 0.5f, color::fade(col().chip, alpha));
    const float frac = std::clamp(armorFrac, 0.0f, 1.0f);
    if (frac > 0.0f)
        style::chip(dl, a0, ImVec2(a0.x + std::floor(std::max(armorH, (a1.x - a0.x) * frac)), a1.y),
                    armorH * 0.5f, color::fade(col().accentAlt, alpha));
}

}
