#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/ui/Menu/skeet_native.hpp"
#include "client/ui/Menu/clickgui.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "client/render/ttf_font.hpp"
#include "client/render/icon_font.hpp"
#include "client/ui/Menu/widgets.hpp"
#include "util/color/themeUtil.hpp"
#include "util/logger/loggerUtil.hpp"

#include "imgui.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <unordered_set>

namespace weaver::clickgui {
namespace {

using ui::col;

constexpr const char* kFont = ttf::kUiFont;

constexpr float kPanelWidth = 214.0f;
constexpr float kPanelGap = 14.0f;
constexpr float kMargin = 20.0f;
constexpr float kRowSpacing = 320.0f;
constexpr float kHeaderH = 40.0f;
constexpr float kRowH = 30.0f;
constexpr float kPad = 14.0f;
constexpr float kRounding = 8.0f;
constexpr float kShadow = 16.0f;
constexpr float kThemeRowH = 24.0f;
constexpr float kSwatchW = 22.0f;
constexpr float kSwatchH = 12.0f;

struct IconStyle {
    const char* glyph;
    float size;
    float zoom;
    bool exact;
};

constexpr IconStyle kIconStyle[(int)Category::Count] = {
    { iconfont::kCombat, 17.0f, 1.0f, true },
    { iconfont::kMovement, 16.0f, 1.0f, false },
    { iconfont::kPlayer, 16.0f, 1.2f, false },
    { iconfont::kUWindMoon, 16.0f, 1.0f, false },
    { iconfont::kMisc, 16.0f, 1.0f, false },
    { iconfont::kDisplay, 16.0f, 1.0f, false },
    { iconfont::kPlayer, 16.0f, 1.2f, false },
};

struct Panel {
    bool placed = false;
    bool open = true;
    bool dragging = false;
    ImVec2 pos{ 0.0f, 0.0f };
    ImVec2 dragFrom{ 0.0f, 0.0f };
    float openT = 1.0f;
    float bodyH = 0.0f;
    float height = 0.0f;
};

bool g_debug = false;
ui::Fonts g_fonts;
ImFont* g_catIcons[(int)Category::Count] = {};
ImFont* g_chevron = nullptr;
int g_iconSlot = 16;
Panel g_panels[(int)Category::Count];
Panel g_themes;
std::unordered_set<const void*> g_open;

float px(float v, float dpi) { return std::round(v * dpi); }

int evenPx(float v, float dpi) {
    const int n = std::max(2, (int)std::lround(v * dpi));
    return n + (n & 1);
}

void toggleOpen(const void* key) {
    if (!g_open.erase(key)) g_open.insert(key);
}

const char* optionName(const std::vector<const char*>& options, int i) {
    return i >= 0 && i < (int)options.size() && options[(size_t)i] ? options[(size_t)i] : "";
}

void placeThemes(float dpi, float w, float gap, float margin, int perRow) {
    if (g_themes.placed) return;
    const int slot = (int)Category::Count;
    g_themes.pos = ImVec2(margin + (float)(slot % perRow) * (w + gap),
                          margin + (float)(slot / perRow) * px(kRowSpacing, dpi));
    g_themes.placed = true;
}

void placePanels(float dpi) {
    const ImGuiIO& io = ImGui::GetIO();
    const float w = px(kPanelWidth, dpi), gap = px(kPanelGap, dpi), margin = px(kMargin, dpi);
    const int perRow = io.DisplaySize.x > 0.0f
                           ? std::max(1, (int)((io.DisplaySize.x - margin * 2.0f + gap) / (w + gap)))
                           : (int)Category::Count;
    for (int i = 0; i < (int)Category::Count; ++i) {
        Panel& p = g_panels[i];
        if (p.placed) continue;
        p.pos = ImVec2(margin + (float)(i % perRow) * (w + gap),
                       margin + (float)(i / perRow) * px(kRowSpacing, dpi));
        p.placed = true;
    }
    placeThemes(dpi, w, gap, margin, perRow);
}

void selector(const ui::Frame& f, float w, Setting* s, const std::vector<const char*>& options,
              const std::function<bool(int)>& isOn, const std::function<void(int)>& onClick,
              const char* value) {
    const float t = ui::tween(ui::anim(s, 10), g_open.count(s) != 0, ui::kOpenTime, f.dt);
    if (ui::dropdown(f, w, s->name, value, t, s)) toggleOpen(s);
    ui::tooltip(f, s->description);
    ui::collapsible(t, ui::anim(s, 11), [&] { ui::chips(f, w, options, isOn, onClick, s); });
}

void drawSetting(const ui::Frame& f, Setting* s, float w) {
    ImGui::PushID(s);
    switch (s->type) {
        case SettingType::Bind: {
            auto* b = static_cast<BindSetting*>(s);
            if (!b->ref) break;
            const bool capturing = binds::captureSetting() == b;
            const std::string key = capturing ? "..." : binds::keyName(b->ref->load());
            if (ui::dropdown(f, w, s->name, key.c_str(), capturing ? 1.0f : 0.0f, s)) {
                if (capturing) binds::cancelCapture();
                else binds::beginCapture(b);
            }
            ui::tooltip(f, capturing ? "Нажми клавишу; Esc — снять бинд" : s->description);
            break;
        }
        case SettingType::Bool: {
            ui::checkbox(f, w, s->name, static_cast<BoolSetting*>(s)->ref, s);
            ui::tooltip(f, s->description);
            break;
        }
        case SettingType::Float: {
            auto* fs = static_cast<FloatSetting*>(s);
            ui::slider(f, w, s->name, fs->ref, fs->min, fs->max, fs->format, false, s);
            ui::tooltip(f, s->description);
            break;
        }
        case SettingType::Int: {
            auto* is = static_cast<IntSetting*>(s);
            if (!is->ref) break;
            float v = (float)*is->ref;
            if (ui::slider(f, w, s->name, &v, (float)is->min, (float)is->max, "%.0f", true, s))
                *is->ref = (int)std::lround(v);
            ui::tooltip(f, s->description);
            break;
        }
        case SettingType::Enum: {
            auto* e = static_cast<EnumSetting*>(s);
            if (!e->get || !e->set) break;
            selector(f, w, s, e->options, [e](int k) { return e->get() == k; },
                     [e](int k) { e->set(k); }, optionName(e->options, e->get()));
            break;
        }
        case SettingType::Mode: {
            auto* m = static_cast<ModeSetting*>(s);
            if (!m->get || !m->set) break;
            selector(f, w, s, m->options, [m](int k) { return m->get() == k; },
                     [m](int k) { m->set(k); }, optionName(m->options, m->get()));
            break;
        }
        case SettingType::List: {
            auto* l = static_cast<ListSetting*>(s);
            if (!l->ref) break;
            std::string value;
            for (int k = 0; k < (int)std::min<size_t>(l->options.size(), 32); ++k) {
                if (!l->has(k)) continue;
                if (!value.empty()) value += ", ";
                value += optionName(l->options, k);
            }
            selector(f, w, s, l->options, [l](int k) { return l->has(k); },
                     [l](int k) { l->flip(k); }, value.empty() ? "нет" : value.c_str());
            break;
        }
    }
    ImGui::PopID();
}

void drawSettings(const ui::Frame& f, Module* m, float w) {
    const float dpi = f.dpi;
    ImGui::Dummy(ImVec2(w, px(2.0f, dpi)));
    for (const auto& s : m->settings())
        if (!s->visible || s->visible()) drawSetting(f, s.get(), w);

    const float pad = px(kPad, dpi);
    ImGui::PushFont(f.fonts.small);
    ImGui::PushStyleColor(ImGuiCol_Text, col().text);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, col().dim);
    ImGui::PushStyleColor(ImGuiCol_Button, col().chip);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col().chipHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, col().track);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, col().chip);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, col().chipHover);
    ImGui::PushStyleColor(ImGuiCol_CheckMark, col().accent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, col().accent);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f * dpi, 3.0f * dpi));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f * dpi);
    ImGui::Indent(pad);
    ImGui::PushTextWrapPos(w - pad);
    m->drawExtra();
    ImGui::PopTextWrapPos();
    ImGui::Unindent(pad);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(9);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(w, px(4.0f, dpi)));
}

void drawModule(const ui::Frame& f, Module* m, float w) {
    const float dpi = f.dpi;
    const float h = px(kRowH, dpi), pad = px(kPad, dpi);
    ImGui::PushID(m);

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + w, p0.y + h);
    if (ImGui::InvisibleButton("##module", ImVec2(w, h))) {
        if (m->holdBind()) binds::beginCapture(m);
        else m->toggle();
    }
    const bool hovered = ImGui::IsItemHovered();
    const bool expandable = !m->settings().empty();
    if (expandable && ImGui::IsItemClicked(ImGuiMouseButton_Right)) toggleOpen(m);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Middle)) {
        if (binds::captureTarget() == m) binds::cancelCapture();
        else binds::beginCapture(m);
    }
    const bool capturing = binds::captureTarget() == m;

    const float hv = ui::tween(ui::anim(m, 0), hovered, ui::kHoverTime, f.dt);
    const float on =
        ui::tween(ui::anim(m, 1, m->enabled() ? 1.0f : 0.0f), m->enabled(), ui::kToggleTime, f.dt);
    const float openT =
        ui::tween(ui::anim(m, 2), expandable && g_open.count(m) != 0, ui::kOpenTime, f.dt);
    float& bodyH = ui::anim(m, 3);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 r0(p0.x + px(6.0f, dpi), p0.y + px(1.0f, dpi));
    const ImVec2 r1(p1.x - px(6.0f, dpi), p1.y - px(1.0f, dpi));
    if (hv > 0.01f) dl->AddRectFilled(r0, r1, color::fade(col().hover, hv), 6.0f * dpi);
    if (capturing) dl->AddRect(r0, r1, col().warn, 6.0f * dpi, 0, 1.2f * dpi);

    ImFont* font = f.fonts.module;
    const ImVec2 tp(p0.x + pad, ui::textY(font, p0.y, h));
    if (on > 0.01f && f.fonts.moduleGlow)
        dl->AddText(f.fonts.moduleGlow, f.fonts.moduleGlow->FontSize, tp,
                    color::fade(col().accent, 0.8f * on), m->name());
    dl->AddText(font, font->FontSize, tp, color::mix(col().text, col().accent, on), m->name());

    float right = p1.x - pad;
    if (expandable) {
        const float cs = ui::chevronSize(f, px(10.0f, dpi));
        ui::chevron(dl, f, ImVec2(std::floor(right - cs * 0.5f), std::floor(p0.y + h * 0.5f)), openT,
                    col().text);
        right -= cs + px(8.0f, dpi);
    }
    if (capturing || m->key() || m->status()) {
        const std::string key = capturing ? std::string("...") : m->status()?std::string(m->status()):binds::keyName(m->key());
        ImFont* sf = f.fonts.small;
        const float kw = sf->CalcTextSizeA(sf->FontSize, FLT_MAX, 0.0f, key.c_str()).x;
        dl->AddText(sf, sf->FontSize, ImVec2(std::floor(right - kw), ui::textY(sf, p0.y, h)),
                    capturing ? col().warn : col().dim, key.c_str());
    }
    if (hovered) {
        const std::string tip =
            capturing ? std::string("нажми клавишу для бинда\nEsc/Delete - снять бинд, СКМ - отмена")
                      : std::string(m->description() ? m->description() : "") +
                            (m->holdBind()
                                ? "\nРаботает при удержании клавиши. ЛКМ/СКМ - бинд, ПКМ - настройки"
                                : "\nЛКМ - вкл/выкл, ПКМ - настройки, СКМ - бинд");
        ui::tooltip(f, tip.c_str());
    }

    if (expandable) ui::collapsible(openT, bodyH, [&] { drawSettings(f, m, w); });
    ImGui::PopID();
}

void drawHeader(const ui::Frame& f, Category c, Panel& p, float w, float h, float openT) {
    const float dpi = f.dpi, pad = px(kPad, dpi);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float cs = ui::chevronSize(f, px(10.0f, dpi));
    const ImVec2 chev(std::floor(p0.x + w - pad - cs * 0.5f), std::floor(p0.y + h * 0.5f));

    ImGui::InvisibleButton("##header", ImVec2(w, h));
    if (ImGui::IsItemActivated()) {
        p.dragFrom = p.pos;
        p.dragging = false;
    }
    if (ImGui::IsItemActive()) {
        const ImVec2 d = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
        const float thr = 4.0f * dpi;
        if (!p.dragging && d.x * d.x + d.y * d.y > thr * thr) p.dragging = true;
        if (p.dragging) p.pos = ImVec2(p.dragFrom.x + d.x, p.dragFrom.y + d.y);
    }
    if (ImGui::IsItemDeactivated()) {
        if (!p.dragging && ImGui::IsItemHovered() &&
            ImGui::GetIO().MousePos.x >= chev.x - cs * 0.5f - px(8.0f, dpi))
            p.open = !p.open;
        p.dragging = false;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) p.open = !p.open;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = p0.x + pad;
    if (ImFont* icon = g_catIcons[(int)c]) {
        const float slot = (float)g_iconSlot;
        ttf::drawGlyph(dl, icon, kIconStyle[(int)c].glyph, ImVec2(x + slot * 0.5f, p0.y + h * 0.5f),
                       col().title);
        x += slot + px(9.0f, dpi);
    }
    ImFont* font = f.fonts.header;
    dl->AddText(font, font->FontSize, ImVec2(x, ui::textY(font, p0.y, h)), col().title,
                categoryName(c));
    ui::chevron(dl, f, chev, openT, col().title);
}


void drawThemeHeader(const ui::Frame& f, Panel& p, float w, float h, float openT) {
    const float dpi = f.dpi, pad = px(kPad, dpi);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float cs = ui::chevronSize(f, px(10.0f, dpi));
    const ImVec2 chev(std::floor(p0.x + w - pad - cs * 0.5f), std::floor(p0.y + h * 0.5f));

    ImGui::InvisibleButton("##themehdr", ImVec2(w, h));
    if (ImGui::IsItemActivated()) {
        p.dragFrom = p.pos;
        p.dragging = false;
    }
    if (ImGui::IsItemActive()) {
        const ImVec2 d = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
        const float thr = 4.0f * dpi;
        if (!p.dragging && d.x * d.x + d.y * d.y > thr * thr) p.dragging = true;
        if (p.dragging) p.pos = ImVec2(p.dragFrom.x + d.x, p.dragFrom.y + d.y);
    }
    if (ImGui::IsItemDeactivated()) {
        if (!p.dragging && ImGui::IsItemHovered() &&
            ImGui::GetIO().MousePos.x >= chev.x - cs * 0.5f - px(8.0f, dpi))
            p.open = !p.open;
        p.dragging = false;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) p.open = !p.open;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float slot = (float)g_iconSlot;
    const float swH = px(kSwatchH, dpi);
    const ImVec2 sw0(std::floor(p0.x + pad), std::floor(p0.y + (h - swH) * 0.5f));
    const ImVec2 sw1(sw0.x + slot, sw0.y + swH);
    ui::gradientRect(dl, sw0, sw1, px(3.0f, dpi), ui::accentA(), ui::accentB());

    ImFont* font = f.fonts.header;
    dl->AddText(font, font->FontSize, ImVec2(sw1.x + px(9.0f, dpi), ui::textY(font, p0.y, h)),
                ui::col().title, "Темы");
    ui::chevron(dl, f, chev, openT, ui::col().title);
}

void drawThemeCell(const ui::Frame& f, int index, float w) {
    const float dpi = f.dpi;
    const float h = px(kThemeRowH, dpi);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();

    ImGui::PushID(index);
    if (ImGui::InvisibleButton("##theme", ImVec2(w, h))) theme::set(index);
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    const bool on = theme::current() == index;
    const float hv = ui::tween(ui::anim(&g_themes, 128 + index), hovered, ui::kHoverTime, f.dt);
    const float sel = ui::tween(ui::anim(&g_themes, 256 + index, on ? 1.0f : 0.0f), on,
                                ui::kToggleTime, f.dt);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 r0(p0.x + px(4.0f, dpi), p0.y + px(1.0f, dpi));
    const ImVec2 r1(p0.x + w - px(4.0f, dpi), p0.y + h - px(1.0f, dpi));
    const float rounding = px(5.0f, dpi);
    if (hv > 0.01f || sel > 0.01f)
        dl->AddRectFilled(r0, r1,
                          color::mix(color::fade(ui::col().hover, hv),
                                     color::fade(ui::col().accent, 0.16f), sel),
                          rounding);

    const float swW = px(kSwatchW, dpi), swH = px(kSwatchH, dpi);
    const ImVec2 s0(std::floor(r0.x + px(6.0f, dpi)), std::floor(p0.y + (h - swH) * 0.5f));
    const ImVec2 s1(s0.x + swW, s0.y + swH);
    ui::gradientRect(dl, s0, s1, px(3.0f, dpi), theme::accentA(index), theme::accentB(index));
    if (sel > 0.01f)
        dl->AddRect(ImVec2(s0.x - 1.5f, s0.y - 1.5f), ImVec2(s1.x + 1.5f, s1.y + 1.5f),
                    color::fade(ui::col().white, 0.55f * sel), px(4.5f, dpi), 0, 1.0f * dpi);

    ImFont* font = f.fonts.label;
    dl->AddText(font, font->FontSize, ImVec2(s1.x + px(8.0f, dpi), ui::textY(font, p0.y, h)),
                color::mix(ui::col().dim, ui::col().text, std::max(sel, hv)), theme::name(index));
}

void drawThemesWindow(const ui::Frame& f) {
    const float dpi = f.dpi;
    const ImGuiIO& io = ImGui::GetIO();
    const float w = px(kPanelWidth, dpi), headerH = px(kHeaderH, dpi);
    Panel& p = g_themes;

    if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f) {
        p.pos.x = std::clamp(p.pos.x, headerH - w, std::max(0.0f, io.DisplaySize.x - headerH));
        p.pos.y = std::clamp(p.pos.y, 0.0f, std::max(0.0f, io.DisplaySize.y - headerH));
    }
    p.pos = ImVec2(std::floor(p.pos.x), std::floor(p.pos.y));
    const float openT = ui::tween(p.openT, p.open, ui::kOpenTime, f.dt);

    ImGui::SetNextWindowPos(p.pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, std::max(p.height, headerH)), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    const bool visible = ImGui::Begin(
        "##weaver_themes", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    if (!visible) {
        ImGui::End();
        ImGui::PopStyleVar();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::PushClipRect(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), false);
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    drawThemeHeader(f, p, w, headerH, openT);
    ui::collapsible(openT, p.bodyH, [&] {
        ImGui::Dummy(ImVec2(w, px(5.0f, dpi)));
        const int rows = (theme::count() + 1) / 2;
        const float colW = std::floor(w * 0.5f);
        for (int r = 0; r < rows; ++r) {
            const ImVec2 rowPos = ImGui::GetCursorScreenPos();
            drawThemeCell(f, r, colW);
            const int right = r + rows;
            if (right < theme::count()) {
                ImGui::SetCursorScreenPos(ImVec2(rowPos.x + colW, rowPos.y));
                drawThemeCell(f, right, colW);
            }
            ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowPos.y + px(kThemeRowH, dpi)));
        }
        ImGui::Dummy(ImVec2(w, px(7.0f, dpi)));
    });
    const float height = std::max(headerH, std::floor(ImGui::GetCursorScreenPos().y - p0.y));
    p.height = height;

    dl->ChannelsSetCurrent(0);
    const ImVec2 p1(p0.x + w, p0.y + height);
    const float rounding = kRounding * dpi;
    ui::glow(dl, ImVec2(p0.x, p0.y + px(2.0f, dpi)), ImVec2(p1.x, p1.y + px(3.0f, dpi)), rounding,
             kShadow * dpi, ui::col().shadow);
    dl->AddRectFilled(p0, p1, ui::col().panel, rounding);
    if (openT > 0.01f)
        dl->AddLine(ImVec2(p0.x, p0.y + headerH - 1.0f), ImVec2(p1.x - 1.0f, p0.y + headerH - 1.0f),
                    color::fade(ui::col().separator, openT), 1.0f);
    dl->ChannelsMerge();

    ImGui::PopClipRect();
    ImGui::End();
    ImGui::PopStyleVar();
}

void drawPanel(const ui::Frame& f, Category c, Panel& p) {
    const float dpi = f.dpi;
    const ImGuiIO& io = ImGui::GetIO();
    const float w = px(kPanelWidth, dpi), headerH = px(kHeaderH, dpi);

    if (io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f) {
        p.pos.x = std::clamp(p.pos.x, headerH - w, std::max(0.0f, io.DisplaySize.x - headerH));
        p.pos.y = std::clamp(p.pos.y, 0.0f, std::max(0.0f, io.DisplaySize.y - headerH));
    }
    p.pos = ImVec2(std::floor(p.pos.x), std::floor(p.pos.y));
    const float openT = ui::tween(p.openT, p.open, ui::kOpenTime, f.dt);

    ImGui::SetNextWindowPos(p.pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(w, std::max(p.height, headerH)), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    char id[32];
    snprintf(id, sizeof(id), "##weaver_cat_%d", (int)c);
    const bool visible = ImGui::Begin(
        id, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    if (!visible) {
        ImGui::End();
        ImGui::PopStyleVar();
        return;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::PushClipRect(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), false);
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    drawHeader(f, c, p, w, headerH, openT);
    const std::vector<Module*> mods = modules::inCategory(c);
    ui::collapsible(openT, p.bodyH, [&] {
        ImGui::Dummy(ImVec2(w, px(4.0f, dpi)));
        if (mods.empty()) {
            const ImVec2 q = ImGui::GetCursorScreenPos();
            const float rowH = px(kRowH, dpi);
            ImGui::Dummy(ImVec2(w, rowH));
            dl->AddText(f.fonts.label, f.fonts.label->FontSize,
                        ImVec2(q.x + px(kPad, dpi), ui::textY(f.fonts.label, q.y, rowH)),
                        col().dim, "Модулей нету");
        }
        for (Module* m : mods) drawModule(f, m, w);
        ImGui::Dummy(ImVec2(w, px(6.0f, dpi)));
    });
    const float height = std::max(headerH, std::floor(ImGui::GetCursorScreenPos().y - p0.y));
    p.height = height;

    dl->ChannelsSetCurrent(0);
    const ImVec2 p1(p0.x + w, p0.y + height);
    const float rounding = kRounding * dpi;
    ui::glow(dl, ImVec2(p0.x, p0.y + px(2.0f, dpi)), ImVec2(p1.x, p1.y + px(3.0f, dpi)), rounding,
             kShadow * dpi, col().shadow);
    dl->AddRectFilled(p0, p1, col().panel, rounding);
    if (openT > 0.01f)
        dl->AddLine(ImVec2(p0.x, p0.y + headerH - 1.0f), ImVec2(p1.x - 1.0f, p0.y + headerH - 1.0f),
                    color::fade(col().separator, openT), 1.0f);
    dl->ChannelsMerge();

    ImGui::PopClipRect();
    ImGui::End();
    ImGui::PopStyleVar();
}

}

void loadAssets(ImGuiIO& io, float dpi) {
    if (!(dpi >= 0.5f && dpi <= 4.0f)) dpi = 1.0f;

    client_gui::skeet_native::load_assets(io,dpi);
    client_gui::umbrella::load_assets(io,dpi);
    const float module = px(15.0f, dpi);
    g_fonts = {};
    g_chevron = nullptr;
    for (ImFont*& icon : g_catIcons) icon = nullptr;
    g_fonts.header = ttf::add(io, kFont, px(17.0f, dpi));
    g_fonts.module = ttf::add(io, kFont, module);
    if (g_fonts.module) g_fonts.moduleGlow = ttf::add(io, kFont, module, { false, 3.5f * dpi });
    g_fonts.label = ttf::add(io, kFont, px(14.0f, dpi));
    g_fonts.small = ttf::add(io, kFont, px(12.0f, dpi));
    if (g_fonts.module)
        LOG_OK("clickgui: шрифт {} (17/15/14/12 px, dpi x{})", kFont, dpi);
    else
        LOG_WARN("clickgui: шрифт {} не загрузился — меню шрифтом HUD", kFont);

    g_iconSlot = evenPx(16.0f, dpi);
    int loaded = 0;
    for (int c = 0; c < (int)Category::Count; ++c) {
        const IconStyle& st = kIconStyle[c];
        const float size = st.size * st.zoom;
        g_catIcons[c] = ttf::add(io, iconfont::kFont,
                                 st.exact ? std::round(size * dpi) : (float)evenPx(size, dpi));
        if (g_catIcons[c]) ++loaded;
    }
    g_chevron = ttf::add(io, iconfont::kFont, (float)evenPx(10.0f, dpi));
    LOG_INFO("clickgui: иконок категорий {}/{}, стрелки {} (шрифт {})", loaded, (int)Category::Count,
             g_chevron ? "есть" : "нет", iconfont::kFont);
}

void draw(float dpi, ImFont* fallback) {
    if (!(dpi >= 0.5f && dpi <= 4.0f)) dpi = 1.0f;
    ui::Frame f;
    f.dpi = dpi;
    f.dt = ImGui::GetIO().DeltaTime;
    f.fonts = g_fonts;
    const ImFont* const fb = fallback ? fallback : ImGui::GetFont();
    for (ImFont** font : { &f.fonts.header, &f.fonts.module, &f.fonts.label, &f.fonts.small })
        if (!*font) *font = (ImFont*)fb;
    f.chevron = g_chevron;

    client_gui::umbrella::draw(dpi);
}

bool& debugOpen() { return g_debug; }

}
