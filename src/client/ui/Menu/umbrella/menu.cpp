// ============================================================================
//  Umbrella menu — 1:1 Dear ImGui replica of "Heroes Overlay" menu
//  All geometry is expressed in design units (screenshot px / 2) * S
// ============================================================================
#define IMGUI_DEFINE_MATH_OPERATORS
#include "menu.h"
#include "umbrella.hpp"
#include "client/ui/Menu/skeet_native.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/modules/combat/friends.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/combat/prediction.hpp"
#include <map>
#include <functional>
#include <fstream>
#include "imgui.h"
#include "imgui_internal.h"
#include "IconsFontAwesome6.h"
#include "font_data.h"
#include "client/render/ttf_font.hpp"
#include "client/render/responsive.hpp"
#include "astral_logo_data.hpp"
#include "island_blur.hpp"
#include "client/render/layers.hpp"
#include "util/color/themeUtil.hpp"
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <algorithm>

// ---------------------------------------------------------------------------
// Palette / themes
// ---------------------------------------------------------------------------
struct Pal
{
    ImU32 accent;
    ImU32 rail, side, content, border1, border2, outer;
    ImU32 card, cardBorder, sep, sel, combo, comboHover;
    ImU32 text, textBright, title, sideText, railIcon, crumb, hdrIcon, placeholder, iconOff;
    ImU32 offTrack, knobOff, sliderBg, knob;
    ImU32 popup, popupBorder, popupSep, keyBox, keyText;
    ImU32 win, winBorder, searchBorder, backdropTop, backdropBottom;
    bool  light;
};
static Pal P;

struct ThemeDef { ImU32 swatchBg; ImU32 accent; ImVec4 tint; bool light; };
static ThemeDef gThemes[6] = {
    { IM_COL32(16, 17, 21, 255),   IM_COL32(207, 54, 54, 255),  ImVec4(1, 2, 6, 0),  false },
    { IM_COL32(230, 230, 230, 255),IM_COL32(207, 54, 54, 255),  ImVec4(0, 0, 0, 0),  true  },
    { IM_COL32(18, 10, 10, 255),   IM_COL32(239, 59, 59, 255),  ImVec4(0, 0, 0, 0),  false },
    { IM_COL32(14, 15, 22, 255),   IM_COL32(224, 94, 142, 255), ImVec4(-1, 0, 6, 0), false },
    { IM_COL32(6, 6, 6, 255),      IM_COL32(118, 118, 118, 255),ImVec4(-6,-6,-6, 0), false },
    { IM_COL32(14, 16, 20, 255),   IM_COL32(125, 158, 203, 255),ImVec4(-1, 1, 5, 0), false },
};

static ImU32 UmbrellaColor(int r, int g, int b, int a = 255) { return IM_COL32(ImClamp(r, 0, 255), ImClamp(g, 0, 255), ImClamp(b, 0, 255), a); }
static ImU32 Tint(int r, int g, int b, const ImVec4& t) { return UmbrellaColor(r + (int)t.x, g + (int)t.y, b + (int)t.z); }
static ImU32 LerpC(ImU32 a, ImU32 b, float t)
{
    ImVec4 A = ImGui::ColorConvertU32ToFloat4(a), B = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImLerp(A, B, ImSaturate(t)));
}
static ImU32 WithA(ImU32 c, float a)
{
    unsigned al = (unsigned)(((c >> 24) & 255) * ImSaturate(a));
    return (c & 0x00FFFFFF) | (al << 24);
}

static void BuildPalette(int theme, ImU32 custom_accent)
{
    ThemeDef td = theme < 6 ? gThemes[theme] : ThemeDef{ IM_COL32(15, 15, 15, 255), custom_accent, ImVec4(0, 0, 0, 0), false };
    const ImVec4& t = td.tint;
    P.light = td.light;
    P.accent = td.accent;
    weaver::theme::set_accent(P.accent);
    if (!td.light)
    {
        P.rail = Tint(16, 16, 17, t);     P.side = Tint(19, 19, 20, t);     P.content = Tint(9, 9, 9, t);
        P.border1 = Tint(32, 32, 37, t);  P.border2 = Tint(26, 26, 29, t);  P.outer = Tint(30, 30, 34, t);
        P.card = Tint(15, 15, 15, t);     P.cardBorder = Tint(26, 26, 26, t); P.sep = Tint(27, 27, 30, t);
        P.sel = Tint(22, 28, 30, t);      P.combo = Tint(22, 25, 28, t);    P.comboHover = Tint(30, 33, 37, t);
        P.text = UmbrellaColor(175, 175, 175);      P.textBright = UmbrellaColor(245, 245, 245); P.title = UmbrellaColor(142, 142, 142);
        P.sideText = UmbrellaColor(150, 153, 163);  P.railIcon = UmbrellaColor(204, 207, 221);  P.crumb = UmbrellaColor(84, 89, 100);
        P.hdrIcon = UmbrellaColor(109, 109, 109);   P.placeholder = UmbrellaColor(111, 111, 111); P.iconOff = UmbrellaColor(102, 102, 102);
        P.offTrack = Tint(23, 24, 27, t); P.knobOff = UmbrellaColor(102, 102, 102);   P.sliderBg = Tint(35, 38, 45, t);
        P.knob = UmbrellaColor(255, 255, 255);
        P.popup = Tint(22, 22, 22, t);    P.popupBorder = Tint(38, 38, 38, t); P.popupSep = Tint(31, 31, 33, t);
        P.keyBox = Tint(36, 39, 44, t);   P.keyText = UmbrellaColor(172, 172, 172);
        P.win = Tint(10, 10, 10, t);      P.winBorder = Tint(26, 26, 26, t); P.searchBorder = Tint(23, 23, 23, t);
        P.backdropTop = Tint(28, 24, 26, t); P.backdropBottom = Tint(7, 7, 9, t);
    }
    else
    {
        P.rail = UmbrellaColor(232, 232, 235);      P.side = UmbrellaColor(238, 238, 240);      P.content = UmbrellaColor(226, 226, 230);
        P.border1 = UmbrellaColor(214, 214, 219);   P.border2 = UmbrellaColor(218, 218, 222);   P.outer = UmbrellaColor(205, 205, 210);
        P.card = UmbrellaColor(247, 247, 248);      P.cardBorder = UmbrellaColor(218, 218, 222); P.sep = UmbrellaColor(230, 230, 233);
        P.sel = UmbrellaColor(222, 226, 230);       P.combo = UmbrellaColor(234, 235, 238);     P.comboHover = UmbrellaColor(224, 226, 230);
        P.text = UmbrellaColor(78, 78, 82);         P.textBright = UmbrellaColor(18, 18, 20);   P.title = UmbrellaColor(120, 120, 126);
        P.sideText = UmbrellaColor(92, 95, 105);    P.railIcon = UmbrellaColor(70, 72, 82);     P.crumb = UmbrellaColor(140, 145, 155);
        P.hdrIcon = UmbrellaColor(140, 140, 145);   P.placeholder = UmbrellaColor(140, 140, 145); P.iconOff = UmbrellaColor(165, 165, 170);
        P.offTrack = UmbrellaColor(222, 223, 227);  P.knobOff = UmbrellaColor(170, 170, 175);   P.sliderBg = UmbrellaColor(220, 222, 228);
        P.knob = UmbrellaColor(255, 255, 255);
        P.popup = UmbrellaColor(250, 250, 251);     P.popupBorder = UmbrellaColor(214, 214, 218); P.popupSep = UmbrellaColor(232, 232, 236);
        P.keyBox = UmbrellaColor(226, 228, 233);    P.keyText = UmbrellaColor(60, 60, 64);
        P.win = UmbrellaColor(240, 240, 242);       P.winBorder = UmbrellaColor(210, 210, 214); P.searchBorder = UmbrellaColor(222, 222, 226);
        P.backdropTop = UmbrellaColor(70, 66, 70);  P.backdropBottom = UmbrellaColor(30, 30, 34);
    }
}

// ---------------------------------------------------------------------------
// Localization
// ---------------------------------------------------------------------------
static int gLang = 0; // 0 = en, 1 = ru
static const char* T(const char* s)
{
    if (gLang != 1) return s;
    static std::unordered_map<std::string, const char*> ru = {
        {"Info Screen","Инфо экран"},{"Aggro Drawer","Агро линии"},{"Camera","Камера"},{"Heroes Overlay","Оверлей героев"},
        {"Info Overlay","Инфо оверлей"},{"Notifications","Уведомления"},{"Offscreen","Вне экрана"},{"Radius","Радиус"},
        {"Show Me More","Показать больше"},{"Visible Settings","Видимость"},{"Ward Helper","Помощник вардов"},
        {"Main","Главная"},{"Search","Поиск"},{"Items Overlay","Оверлей предметов"},{"Skills Overlay","Оверлей скиллов"},
        {"Modifiers Overlay","Оверлей модификаторов"},{"Bars Overlay","Оверлей полосок"},{"Extra Settings","Доп. настройки"},
        {"Enable","Включить"},{"Settings","Настройки"},{"Show On","Показывать на"},{"Align","Выравнивание"},
        {"Minified","Компактно"},{"Custom Bars","Свои полоски"},{"Experience","Опыт"},{"OnHover Radius","Радиус наведения"},
        {"Enemies","Враги"},{"Allies","Союзники"},{"Local","Свой"},{"Top","Сверху"},{"Bottom","Снизу"},{"Left","Слева"},
        {"Right","Справа"},{"Health","Здоровье"},{"Mana","Мана"},{"Theme Colors","Цвета темы"},{"Size","Размер"},
        {"Opacity","Прозрачность"},{"Hover Opacity","При наведении"},{"New Bind","Новый бинд"},{"Bind List","Список биндов"},
        {"Copy Lua Path","Копировать Lua путь"},{"Reset","Сбросить"},{"Key","Клавиша"},{"Type","Тип"},{"Value","Значение"},
        {"Toggle","Переключ."},{"Hold","Удержание"},{"Always","Всегда"},{"Menu Bind","Бинд меню"},{"Reload Bind","Бинд перезагрузки"},
        {"Log Window","Окно логов"},{"Binds Island","Остров биндов"},{"Enable Scripts","Скрипты"},{"Language","Язык"},
        {"Animation Duration","Длит. анимации"},{"Developer Mode","Режим разработчика"},{"Visual","Внешний вид"},
        {"Menu Blur Factor","Размытие меню"},{"Disable Shadows","Отключить тени"},{"Menu Scale","Масштаб меню"},
        {"Enable Visuals","Включить визуалы"},{"Theme","Тема"},{"Serverside","Серверные"},{"Clientside","Клиентские"},
        {"Developer","Разработка"},{"Log","Лог"},{"No binds yet","Биндов пока нет"},{"Nothing here yet","Здесь пока пусто"},
        {"Favorites","Избранное"},{"World","Мир"},{"Heroes","Герои"},{"Abilities","Способности"},{"Effects","Эффекты"},
        {"Utility","Утилиты"},{"Scripts","Скрипты"},{"Cloud","Облако"},{"This module has no options yet.","У этого модуля пока нет опций."},
        {"Copied","Скопировано"},{"Reset to default","Сброшено"},{"Press","Нажмите"},{"to open the menu","чтобы открыть меню"},
        {"Scripts reloaded","Скрипты перезагружены"},{"Custom color","Свой цвет"},{"Close","Закрыть"},{"Binds","Бинды"},
        {"Notifications are enabled","Уведомления включены"},{"Press a key... (Esc = none)","Нажмите клавишу... (Esc = нет)"},
    };
    auto it = ru.find(s);
    return it != ru.end() ? it->second : s;
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
struct GearCfg { bool themeColors = true; float size = 29.f, opacity = 100.f, hoverOpacity = 60.f; };

struct State
{
    // Heroes overlay
    bool  itemsEnable = true;  int itemsShowOn = 1; int itemsAlign = 3;
    bool  skillsEnable = true; bool skillsMinified = false; int skillsShowOn = 3; int skillsAlign = 0;
    bool  modEnable = true;    int modShowOn = 5; int modAlign = 0;
    bool  barsEnable = true;   int barsCustom = 0; bool barsExp = false;
    float hoverRadius = 110.f;
    // settings
    int   menuKey = ImGuiKey_RightShift, reloadKey = ImGuiKey_F7;
    bool  logWindow = false, bindsIsland = true;
    int   scripts = 3; int lang = 0; float animDur = 120.f; bool devMode = true;
    bool disableShadows = true; int scaleIdx = 4; bool enableVisuals = true;
    int   theme = 2; ImVec4 customAccent = ImVec4(0.94f, 0.23f, 0.23f, 1.f);
};
static State st;
static State stDefault;

struct Bind
{
    std::string path, label;
    bool* target = nullptr;
    int   key = ImGuiKey_None;
    int   type = 0;          // 0 toggle, 1 hold, 2 always
    bool  value = true;
    bool  visible = true;
};
static std::vector<Bind> gBinds;

struct CtxTarget
{
    std::string path, label;
    bool* b = nullptr; int* i = nullptr; float* f = nullptr;
    bool db = false; int di = 0; float df = 0.f;
};
static CtxTarget gCtx;
static bool      gCtxRequest = false;
static ImVec2    gCtxPos;
static int       gEditBind = -1;
static bool      gBindPanelRequest = false;
static ImVec2    gBindPanelPos;
static ImVec2    gColorPickPos;

static GearCfg*  gGearCfg = nullptr;
static std::string gGearTitle;
static bool      gGearRequest = false;
static ImVec2    gGearAnchor;
static bool      gBindListRequest = false;
static bool      gColorPickRequest = false;

static int*      gListenKey = nullptr;     // key box waiting for input
static std::unordered_map<std::string, GearCfg> gGears;

static bool  gVisible = true;
static bool  gSettingsOpen = true;
static int   gRail = 2;                     // selected rail category (Info Screen)
static int   gPage = 2;                     // Heroes Overlay
static char  gSearch[64] = "";
static float S = 1.f;
static ImVec2 gMenuPos(40, 40), gSettingsPos(900, 40);
static bool  gPosSet = false;

struct Toast { std::string text; float t; };
static std::vector<Toast> gToasts;
static std::vector<std::string> gLog;

static void Log(const std::string& s)
{
    char buf[32]; snprintf(buf, sizeof(buf), "[%7.2f] ", ImGui::GetTime());
    gLog.push_back(buf + s);
    if (gLog.size() > 200) gLog.erase(gLog.begin());
}
static void Notify(const std::string& s) { gToasts.push_back({ s, 0.f }); Log(s); }

static const int kScales[5] = { 100, 125, 150, 175, 200 };

// ---------------------------------------------------------------------------
// Fonts & drawing helpers
// ---------------------------------------------------------------------------
static ImFont* FText = nullptr;
static ImFont* FBold = nullptr;
static ImFont* FIcon = nullptr;
static ImFont* FLogo = nullptr;

static const float kText = 18.6f;   // body text size (design units)
static const float kIcon = 15.f;   // icon size (design units)

static std::unordered_map<ImGuiID, float> gAnim;
static float Anim(ImGuiID id, float target, float speed = 14.f)
{
    auto it = gAnim.find(id);
    if (it == gAnim.end()) { gAnim[id] = target; return target; }
    float dur = ImMax(10.f, st.animDur) / 100.f;
    float k = 1.f - expf(-speed * ImGui::GetIO().DeltaTime / dur);
    it->second += (target - it->second) * k;
    if (fabsf(target - it->second) < 0.002f) it->second = target;
    return it->second;
}

static ImVec2 O; // current origin (window pos)
static inline ImVec2 Pt(float x, float y) { return ImVec2(O.x + x * S, O.y + y * S); }
static inline float  U(float v) { return v * S; }

static void FadeVerts(ImDrawList* dl, int v0, float x0, float x1)
{
    for (int i = v0; i < dl->VtxBuffer.Size; i++)
    {
        ImDrawVert& v = dl->VtxBuffer[i];
        float t = ImSaturate((v.pos.x - x0) / ImMax(1.f, x1 - x0));
        v.col = WithA(v.col, 1.f - t);
    }
}

static float gDpi=1;
static float gFontScale=1,gLayoutScale=0;
static ImVec2 gLayoutDisplay{};
static ImVec4 gBlurSliderBounds{};
static float MenuScale(){return client_gui::responsive::menu_scale(ImGui::GetIO().DisplaySize,gDpi,kScales[st.scaleIdx]*.01f,gSettingsOpen);}
static void FitWindows(){
 auto display=ImGui::GetIO().DisplaySize;if(display.x<=0||display.y<=0)return;
 float unit=MenuScale(),edge=client_gui::responsive::margin(gDpi);
 ImVec2 previousMenu=gMenuPos,previousSettings=gSettingsPos;
 bool changed=gLayoutScale<=0||std::abs(unit-gLayoutScale)>.001f||display.x!=gLayoutDisplay.x||display.y!=gLayoutDisplay.y;
 if(gLayoutScale<=0){gMenuPos=ImVec2(edge,edge);gSettingsPos=ImVec2(edge+854*unit,edge);}
 else if(std::abs(unit-gLayoutScale)>.001f||display.x!=gLayoutDisplay.x||display.y!=gLayoutDisplay.y){
  float ratio=unit/gLayoutScale;
  gMenuPos=ImVec2(gMenuPos.x*ratio,gMenuPos.y*ratio);gSettingsPos=ImVec2(gSettingsPos.x*ratio,gSettingsPos.y*ratio);
 }
 gMenuPos=client_gui::responsive::clamp_position(gMenuPos,ImVec2(838*unit,559*unit),display,edge);
 gSettingsPos=client_gui::responsive::clamp_position(gSettingsPos,ImVec2(323*unit,727*unit),display,edge);
 gPosSet|=changed||previousMenu.x!=gMenuPos.x||previousMenu.y!=gMenuPos.y||previousSettings.x!=gSettingsPos.x||previousSettings.y!=gSettingsPos.y;
 gLayoutScale=unit;gLayoutDisplay=display;
}
static bool gFontsDirty=false,gDemo=false,gHostInitialized=false;
static float gVisibility=0,gTransitionStart=0,gTransitionTime=0;
static bool gTransitionTarget=false;
struct IslandEntry {std::string name,key;float visibility=0,activation=0;bool present=false,active=false;};
static std::vector<IslandEntry> gIslandEntries;
static float gIslandWidth=0;
static ImVec4 gIslandHeaderColor{},gIslandTitleColor{},gIslandIconColor{};
static bool gIslandColorsReady=false;
struct AnimationSlice {int vertices=0,commands=0;};
static void AnimateDrawList(ImDrawList* list,AnimationSlice before,ImVec2 pivot,float scale,float alpha,bool transform){
 for(int i=before.vertices;i<list->VtxBuffer.Size;++i){auto& vertex=list->VtxBuffer[i];
  if(transform)vertex.pos=pivot+(vertex.pos-pivot)*scale;
  unsigned opacity=(vertex.col>>IM_COL32_A_SHIFT)&255;
  vertex.col=(vertex.col&~IM_COL32_A_MASK)|(unsigned(opacity*alpha)<<IM_COL32_A_SHIFT);
 }
 if(transform)for(int i=before.commands;i<list->CmdBuffer.Size;++i){auto& rect=list->CmdBuffer[i].ClipRect;
  rect=ImVec4(pivot.x+(rect.x-pivot.x)*scale,pivot.y+(rect.y-pivot.y)*scale,pivot.x+(rect.z-pivot.x)*scale,pivot.y+(rect.w-pivot.y)*scale);
 }
}
static std::map<std::pair<int,int>,ImFont*> gSizedFonts;
static ImFont* PickFont(ImFont* font,float designSize){int kind=font==FBold?1:font==FIcon?2:0;auto found=gSizedFonts.find({kind,int(std::lround(designSize*100))});auto* base=found==gSizedFonts.end()?font:found->second;return weaver::ttf::at(base,std::round(designSize*S));}
static void PushSizedFont(ImFont* font,float pixels){ImGui::PushFont(PickFont(font,pixels/S));}
static void PopSizedFont(){ImGui::PopFont();}
static float TextW(const char* t, float size = kText, ImFont* f = nullptr)
{
    if (!f) f = FText;
    f=PickFont(f,size);
    return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, t).x;
}

// Text vertically centred on cy, left aligned at x. Optional clip + fade at the right.
static void TextL(ImDrawList* dl, float x, float cy, ImU32 col, const char* t, float size = kText, float clip_x = FLT_MAX, float fade = 0.f, ImFont* f = nullptr)
{
    if (!f) f = FText;
    f=PickFont(f,size);
    float h = f->FontSize;
    ImVec2 p(IM_ROUND(x), IM_ROUND(cy - h * 0.5f - h * 0.035f));
    int v0 = dl->VtxBuffer.Size;
    bool clip = clip_x < FLT_MAX;
    if (clip) dl->PushClipRect(ImVec2(x - 4, cy - h), ImVec2(clip_x, cy + h), true);
    dl->AddText(f, h, p, col, t);
    if (clip) { dl->PopClipRect(); if (fade > 0.f) FadeVerts(dl, v0, clip_x - fade, clip_x); }
}
static void TextR(ImDrawList* dl, float right, float cy, ImU32 col, const char* t, float size = kText)
{
    TextL(dl, right - TextW(t, size), cy, col, t, size);
}

static void Icon(ImDrawList* dl, const char* ic, float size, ImVec2 c, ImU32 col, ImFont* f = nullptr)
{
    if (!f) f = FIcon;
    f=PickFont(f,size);
    unsigned int cp = 0; ImTextCharFromUtf8(&cp, ic, nullptr);
    float sz = f->FontSize;
    const ImFontGlyph* g = f->FindGlyphNoFallback((ImWchar)cp);
    float glyphScale = sz / f->FontSize;
    ImVec2 off = g ? ImVec2((g->X0 + g->X1) * 0.5f * glyphScale, (g->Y0 + g->Y1) * 0.5f * glyphScale) : ImVec2(sz * 0.5f, sz * 0.5f);
    dl->AddText(f, sz, ImVec2(IM_ROUND(c.x - off.x), IM_ROUND(c.y - off.y)), col, ic);
}

// Custom drawn pseudo icons: "@ooo" "@exp" "@0110" "@curly" "@rays" "@folder" "@newbind"
static void DrawIcon(ImDrawList* dl, const char* ic, ImVec2 c, ImU32 col, float size = kIcon)
{
    if (!ic) return;
    if (ic[0] != '@') { Icon(dl, ic, size, c, col); return; }
    float th = ImMax(1.f, U(1.1f));
    if (!strcmp(ic, "@ooo"))
    {
        for (int i = -1; i <= 1; i++) dl->AddCircle(ImVec2(c.x + i * U(4.6f), c.y), U(1.7f), col, 12, th);
    }
    else if (!strcmp(ic, "@exp"))
    {
        dl->AddLine(ImVec2(c.x - U(7.5f), c.y), ImVec2(c.x - U(1.5f), c.y), col, U(1.6f));
        dl->AddLine(ImVec2(c.x + U(3.5f), c.y), ImVec2(c.x + U(7.5f), c.y), col, U(1.6f));
        dl->AddRectFilled(ImVec2(c.x - U(2.f), c.y - U(3.5f)), ImVec2(c.x + U(3.f), c.y + U(3.5f)), col, U(1.f));
        dl->AddRectFilled(ImVec2(c.x - U(0.5f), c.y - U(1.5f)), ImVec2(c.x + U(1.5f), c.y + U(1.5f)), P.card);
    }
    else if (!strcmp(ic, "@0110"))
    {
        float fs = 12.5f;
        for (int k = 0; k < 2; k++)
        {
            float ox = k * U(0.45f);
            TextL(dl, c.x - TextW("01", fs, FBold) * 0.5f + ox, c.y - U(4.6f), col, "01", fs, FLT_MAX, 0, FBold);
            TextL(dl, c.x - TextW("10", fs, FBold) * 0.5f + ox, c.y + U(4.9f), col, "10", fs, FLT_MAX, 0, FBold);
        }
    }
    else if (!strcmp(ic, "@curly"))
    {
        float fs = 20.f;
        for (int k = 0; k < 2; k++)
            TextL(dl, c.x - TextW("{ }", fs, FBold) * 0.5f + k * U(0.5f), c.y - U(0.5f), col, "{ }", fs, FLT_MAX, 0, FBold);
    }
    else if (!strcmp(ic, "@rays"))
    {
        float t = U(1.5f);
        dl->AddLine(ImVec2(c.x - U(8.5f), c.y + U(4.f)), ImVec2(c.x + U(8.5f), c.y + U(4.f)), col, t);
        for (int i = 0; i < 5; i++)
        {
            float a = IM_PI + IM_PI * (i + 0.5f) / 5.f;
            ImVec2 d(cosf(a), sinf(a));
            ImVec2 base(c.x, c.y + U(4.f));
            dl->AddLine(ImVec2(base.x + d.x * U(4.5f), base.y + d.y * U(4.5f)), ImVec2(base.x + d.x * U(8.f), base.y + d.y * U(8.f)), col, t);
        }
        dl->AddCircleFilled(ImVec2(c.x - U(4.f), c.y + U(1.2f)), U(1.f), col);
        dl->AddCircleFilled(ImVec2(c.x + U(4.f), c.y + U(1.2f)), U(1.f), col);
    }
    else if (!strcmp(ic, "@newbind"))
    {
        Icon(dl, ICON_FA_LAYER_GROUP, size, ImVec2(c.x - U(1.5f), c.y), col);
        ImVec2 pc(c.x + U(5.f), c.y + U(4.f));
        dl->AddCircleFilled(pc, U(5.f), P.popup);
        dl->AddCircle(pc, U(3.8f), col, 16, U(1.3f));
        dl->AddLine(ImVec2(pc.x - U(2.f), pc.y), ImVec2(pc.x + U(2.f), pc.y), col, U(1.2f));
        dl->AddLine(ImVec2(pc.x, pc.y - U(2.f)), ImVec2(pc.x, pc.y + U(2.f)), col, U(1.2f));
    }
    else if (!strcmp(ic, "@drop"))
    {
        Icon(dl, ICON_FA_DROPLET, size, ImVec2(c.x - U(1.5f), c.y + U(0.5f)), col);
        dl->AddCircle(ImVec2(c.x + U(5.5f), c.y - U(5.f)), U(1.7f), col, 12, U(1.2f));
    }
    else if (!strcmp(ic, "@folder"))
    {
        Icon(dl, ICON_FA_FOLDER, size, c, col);
        Icon(dl, ICON_FA_GEAR, size * 0.5f, ImVec2(c.x, c.y + U(1.f)), P.win);
    }
}

static void Shadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float strength = 1.f)
{
    if (st.disableShadows) return;
    dl->PushClipRectFullScreen();
    for (int i = 0; i < 12; i++)
    {
        float e = (i + 1) * U(1.5f);
        dl->AddRectFilled(ImVec2(a.x - e, a.y - e + U(4)), ImVec2(b.x + e, b.y + e + U(4)), IM_COL32(0, 0, 0, (int)(9 * strength)), r + e);
    }
    dl->PopClipRect();
}

// Invisible button at absolute rect
static bool Btn(const char* id, ImVec2 a, ImVec2 b, bool overlap = false, ImGuiButtonFlags flags = 0)
{
    ImGui::SetCursorScreenPos(a);
    if (overlap) ImGui::SetNextItemAllowOverlap();
    return ImGui::InvisibleButton(id, ImVec2(ImMax(1.f, b.x - a.x), ImMax(1.f, b.y - a.y)), flags);
}

static void Chevron(ImDrawList* dl, ImVec2 c, ImU32 col)
{
    ImVec2 pts[3] = { ImVec2(c.x - U(5.3f), c.y - U(2.6f)), ImVec2(c.x, c.y + U(2.6f)), ImVec2(c.x + U(5.3f), c.y - U(2.6f)) };
    dl->AddPolyline(pts, 3, col, 0, U(1.8f));
}

static void Toggle(ImDrawList* dl, ImGuiID id, float right, float cy, bool v)
{
    float t = Anim(id, v ? 1.f : 0.f, 16.f);
    ImVec2 a(right - U(30), cy - U(8)), b(right, cy + U(8));
    // track
    dl->AddRectFilled(a, b, LerpC(P.offTrack, LerpC(P.card, P.accent, 0.17f), t), U(8));
    // knob
    float kx = ImLerp(a.x + U(8), b.x - U(8), t);
    if (t > 0.01f)
    {
        dl->PushClipRect(a, b, true);
        for (int i = 1; i <= 4; i++) dl->AddCircleFilled(ImVec2(kx - U(0.9f) * i, cy), U(8), IM_COL32(0, 0, 0, (int)(14 * t)), 32);
        dl->PopClipRect();
    }
    dl->AddCircleFilled(ImVec2(kx, cy), U(8), LerpC(P.knobOff, P.accent, t), 32);
}

static std::string Lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
static std::string PathOf(const char* a, const char* b)
{
    std::string s = Lower(std::string("info_screen.heroes_overlay.") + a + "." + b);
    for (auto& c : s) if (c == ' ') c = '_';
    return s;
}

static const char* KeyName(int k)
{
    switch (k)
    {
    case ImGuiKey_None: return "NONE";
    case ImGuiKey_Insert: return "INS";      case ImGuiKey_Delete: return "DEL";
    case ImGuiKey_Home: return "HOME";       case ImGuiKey_End: return "END";
    case ImGuiKey_PageUp: return "PGUP";     case ImGuiKey_PageDown: return "PGDN";
    case ImGuiKey_LeftShift: return "LSHIFT";case ImGuiKey_RightShift: return "RSHIFT";
    case ImGuiKey_LeftCtrl: return "LCTRL";  case ImGuiKey_RightCtrl: return "RCTRL";
    case ImGuiKey_LeftAlt: return "LALT";    case ImGuiKey_RightAlt: return "RALT";
    case ImGuiKey_Space: return "SPACE";     case ImGuiKey_Escape: return "ESC";
    case ImGuiKey_Enter: return "ENTER";     case ImGuiKey_Tab: return "TAB";
    case ImGuiKey_Backspace: return "BKSP";  case ImGuiKey_CapsLock: return "CAPS";
    case ImGuiKey_MouseMiddle: return "MMB"; case ImGuiKey_MouseX1: return "MB4"; case ImGuiKey_MouseX2: return "MB5";
    default: break;
    }
    const char* n = ImGui::GetKeyName((ImGuiKey)k);
    return n && n[0] ? n : "?";
}

// ---------------------------------------------------------------------------
// Popup helper (custom drawn, fade + slide in)
// ---------------------------------------------------------------------------
struct PopupFrame { ImDrawList* dl; int v0; float fade; };
static std::vector<PopupFrame> gPopupStack;

static bool PopupBegin(const char* id, ImVec2 pos, ImVec2 size, float rounding = 5.f)
{
    ImGuiID pid = ImGui::GetID(id);
    if (!ImGui::IsPopupOpen(pid, 0)) { gAnim[pid ^ 0x5bd1e995] = 0.f; return false; }
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    pos.x = ImClamp(pos.x, 4.f, ImMax(4.f, ds.x - size.x - 4.f));
    pos.y = ImClamp(pos.y, 4.f, ImMax(4.f, ds.y - size.y - 4.f));
    ImGui::SetNextWindowPos(ImFloor(pos));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(0, 0, 0, 0));
    bool open = ImGui::BeginPopup(id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    if (!open) return false;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float fade = Anim(pid ^ 0x5bd1e995, 1.f, 20.f);
    gPopupStack.push_back({ dl, dl->VtxBuffer.Size, fade });
    ImVec2 a = ImGui::GetWindowPos(), b(a.x + size.x, a.y + size.y);
    Shadow(dl, a, b, U(rounding));
    dl->AddRectFilled(a, b, P.popup, U(rounding));
    dl->AddRect(a, b, P.popupBorder, U(rounding), 0, 1.f);
    return true;
}
static void PopupEnd()
{
    PopupFrame f = gPopupStack.back(); gPopupStack.pop_back();
    if (f.fade < 1.f)
    {
        float dy = (1.f - f.fade) * U(5.f);
        for (int i = f.v0; i < f.dl->VtxBuffer.Size; i++)
        {
            ImDrawVert& v = f.dl->VtxBuffer[i];
            v.col = WithA(v.col, f.fade);
            v.pos.y -= dy;
        }
    }
    ImGui::EndPopup();
}

// ---------------------------------------------------------------------------
// Card + rows
// ---------------------------------------------------------------------------
struct CardCtx
{
    ImDrawList* dl; float x, y, w, cur, pad; bool first; bool bg; const char* title;
};
static CardCtx C;

static void CardBegin(const char* title, ImVec2 pos, float w, bool bg = true, float pad = 12.f, float title_cy = 18.5f, float first_row = 32.5f)
{
    C.dl = ImGui::GetWindowDrawList();
    C.x = pos.x; C.y = pos.y; C.w = w; C.pad = U(pad); C.first = true; C.bg = bg; C.title = title;
    C.cur = pos.y + U(first_row);
    ImGui::PushID(title ? title : "##card");
    if (bg) { C.dl->ChannelsSplit(2); C.dl->ChannelsSetCurrent(1); }
    if (title) TextL(C.dl, C.x + C.pad, C.y + U(title_cy), P.title, T(title));
}
static float CardEnd()
{
    float h = C.cur - C.y;
    ImGui::PopID();
    if (C.bg)
    {
        C.dl->ChannelsSetCurrent(0);
        ImVec2 a(C.x, C.y), b(C.x + C.w, C.cur);
        C.dl->AddRectFilled(a, b, P.card, U(5));
        C.dl->AddRect(a, b, P.cardBorder, U(5), 0, 1.f);
        C.dl->ChannelsMerge();
    }
    return h;
}

struct Row { ImVec2 a, b; float cy, left, right, iconX, labelX; };
static Row RowBegin(float h, bool has_icon = true)
{
    Row r;
    if (!C.first)
        C.dl->AddLine(ImVec2(C.x + C.pad, C.cur), ImVec2(C.x + C.w - C.pad, C.cur), C.bg ? P.sep : P.popupSep, 1.f);
    C.first = false;
    r.a = ImVec2(C.x, C.cur); r.b = ImVec2(C.x + C.w, C.cur + U(h));
    r.cy = C.cur + U(h) * 0.5f;
    r.left = C.x + C.pad; r.right = C.x + C.w - C.pad;
    r.iconX = r.left + U(10);
    r.labelX = has_icon ? r.left + U(28) : r.left;
    C.cur += U(h);
    return r;
}

static void OpenContext(const char* label, bool* b, int* i, float* f, bool db, int di, float df)
{
    gCtx = CtxTarget();
    gCtx.path = PathOf(C.title ? C.title : "settings", label);
    gCtx.label = std::string(C.title ? C.title : "Settings") + " / " + label;
    gCtx.b = b; gCtx.i = i; gCtx.f = f; gCtx.db = db; gCtx.di = di; gCtx.df = df;
    gCtxRequest = true;
    gCtxPos = ImGui::GetIO().MousePos;
}
static bool RowRightClicked(const Row& r)
{
    return ImGui::IsWindowHovered(ImGuiHoveredFlags_None) && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && ImGui::IsMouseHoveringRect(r.a, r.b);
}

static bool GearButton(const char* id, ImVec2 c, GearCfg* cfg, const char* title)
{
    ImVec2 a(c.x - U(10), c.y - U(10)), b(c.x + U(10), c.y + U(10));
    bool pressed = Btn(id, a, b);
    bool hov = ImGui::IsItemHovered();
    float t = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f);
    Icon(C.dl, ICON_FA_GEAR, kIcon, c, LerpC(P.text, P.textBright, t));
    if (pressed && cfg)
    {
        gGearCfg = cfg; gGearTitle = title; gGearRequest = true; gGearAnchor = c;
    }
    return pressed;
}

static GearCfg* Gear(const char* key) { return &gGears[key]; }

// Toggle row. icon may be nullptr / "@..." / FA glyph. Returns true when toggled.
static bool RowToggle(const char* icon, const char* label, bool* v, GearCfg* gear = nullptr, float h = 38.f)
{
    ImGui::PushID(label);
    Row r = RowBegin(h, icon != nullptr);
    bool def = *v;
    { auto it = gAnim.find(ImGui::GetID("##def")); if (it == gAnim.end()) gAnim[ImGui::GetID("##def")] = def ? 1.f : 0.f; else def = it->second > 0.5f; }
    bool pressed = Btn("##row", r.a, r.b, true);
    bool hov = ImGui::IsItemHovered();
    if (pressed) { *v = !*v; Log(std::string(label) + (*v ? " -> on" : " -> off")); }
    float t = Anim(ImGui::GetID("##lbl"), *v ? 1.f : 0.f, 16.f);
    ImU32 tc = LerpC(P.text, P.textBright, t);
    if (hov && !*v) tc = LerpC(tc, P.textBright, 0.25f);
    DrawIcon(C.dl, icon, ImVec2(r.iconX, r.cy), LerpC(P.iconOff, P.accent, t));
    float tr = r.right - U(30);
    if (gear) tr -= U(25);
    TextL(C.dl, r.labelX, r.cy, tc, T(label), kText, tr - U(4), U(12));
    Toggle(C.dl, ImGui::GetID("##tg"), r.right, r.cy, *v);
    if (gear) GearButton("##gear", ImVec2(r.right - U(30) - U(12.5f), r.cy), gear, C.title ? C.title : label);
    if (RowRightClicked(r)) OpenContext(label, v, nullptr, nullptr, def, 0, 0);
    ImGui::PopID();
    return pressed;
}

// Combo dropdown popup (centered vertically on the combo, same width)
static bool ComboPopup(const char* id, ImVec2 a, ImVec2 b, const char* const* items, int n, int* val, bool multi)
{
    bool changed = false;
    float ih = U(25), pad = U(2.5f);
    float h = ih * n + pad * 2;
    float w = b.x - a.x;
    float cy = (a.y + b.y) * 0.5f;
    ImVec2 pos(a.x, cy - h * 0.5f);
    if (n == 1) pos.y = a.y;
    if (PopupBegin(id, pos, ImVec2(w, h), 4.f))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        for (int i = 0; i < n; i++)
        {
            ImGui::PushID(i);
            ImVec2 ia(wp.x + U(3), wp.y + pad + ih * i), ib(wp.x + w - U(3), wp.y + pad + ih * (i + 1));
            bool pressed = Btn("##it", ia, ib);
            bool hov = ImGui::IsItemHovered();
            float ht = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f, 20.f);
            if (ht > 0.01f) dl->AddRectFilled(ia, ib, WithA(P.comboHover, ht), U(3));
            bool sel = multi ? ((*val >> i) & 1) != 0 : *val == i;
            float icy = (ia.y + ib.y) * 0.5f;
            if (sel)
            {
                Icon(dl, ICON_FA_CHECK, 14.f, ImVec2(wp.x + U(17.5f), icy), P.accent);
                TextL(dl, wp.x + U(30.5f), icy, P.accent, T(items[i]), kText, wp.x + w - U(6), U(8));
            }
            else
                TextL(dl, wp.x + U(12), icy, LerpC(P.text, P.textBright, 0.7f), T(items[i]), kText, wp.x + w - U(6), U(8));
            if (pressed)
            {
                changed = true;
                if (multi) *val ^= (1 << i);
                else { *val = i; ImGui::CloseCurrentPopup(); }
            }
            ImGui::PopID();
        }
        PopupEnd();
    }
    return changed;
}

static std::string ComboText(const char* const* items, int n, int val, bool multi)
{
    if (!multi) return (val >= 0 && val < n) ? T(items[val]) : "";
    std::string s;
    for (int i = 0; i < n; i++) if ((val >> i) & 1) { if (!s.empty()) s += ", "; s += T(items[i]); }
    if (s.empty()) s = "-";
    return s;
}

static bool ComboBox(const char* id, ImVec2 a, ImVec2 b, const char* const* items, int n, int* val, bool multi)
{
    ImGui::PushID(id);
    bool pressed = Btn("##cb", a, b);
    bool hov = ImGui::IsItemHovered();
    float t = Anim(ImGui::GetItemID(), hov ? 1.f : 0.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, LerpC(P.combo, P.comboHover, t), U(4));
    float cy = (a.y + b.y) * 0.5f;
    std::string txt = ComboText(items, n, *val, multi);
    float chevX = b.x - U(15);
    TextL(dl, a.x + U(8.5f), cy, LerpC(P.text, P.textBright, t * 0.4f), txt.c_str(), kText, chevX - U(8), U(11));
    Chevron(dl, ImVec2(chevX, cy + U(0.3f)), LerpC(P.text, P.textBright, t * 0.4f));
    if (pressed) ImGui::OpenPopup("##drop");
    bool changed = ComboPopup("##drop", a, b, items, n, val, multi);
    ImGui::PopID();
    return changed;
}

static bool RowCombo(const char* icon, const char* label, int* val, const char* const* items, int n, bool multi, GearCfg* gear = nullptr, float h = 44.f)
{
    ImGui::PushID(label);
    Row r = RowBegin(h, icon != nullptr);
    int def = *val;
    { ImGuiID did = ImGui::GetID("##def"); auto it = gAnim.find(did); if (it == gAnim.end()) gAnim[did] = (float)def; else def = (int)it->second; }
    Btn("##row", r.a, r.b, true);
    DrawIcon(C.dl, icon, ImVec2(r.iconX, r.cy), P.accent);
    ImVec2 ca(r.right - U(120), r.cy - U(12)), cb(r.right, r.cy + U(12));
    float tr = ca.x - (gear ? U(25) : 0.f);
    TextL(C.dl, r.labelX, r.cy, P.text, T(label), kText, tr - U(4), U(12));
    if (gear) GearButton("##gear", ImVec2(ca.x - U(12.5f), r.cy), gear, C.title ? C.title : label);
    bool changed = ComboBox("##combo", ca, cb, items, n, val, multi);
    if (RowRightClicked(r)) OpenContext(label, nullptr, val, nullptr, false, def, 0);
    ImGui::PopID();
    return changed;
}

static bool RowSlider(const char* icon, const char* label, float* v, float mn, float mx, const char* fmt, float h = 54.5f, float label_off = 18.f, float track_off = 39.f)
{
    ImGui::PushID(label);
    Row r = RowBegin(h, icon != nullptr);
    float def = *v;
    { ImGuiID did = ImGui::GetID("##def"); auto it = gAnim.find(did); if (it == gAnim.end()) gAnim[did] = def; else def = it->second; }
    float ly = r.a.y + U(label_off), ty = r.a.y + U(track_off);
    DrawIcon(C.dl, icon, ImVec2(r.iconX, ly), P.accent);
    char buf[32]; snprintf(buf, sizeof(buf), fmt, *v);
    float vw = TextW(buf);
    TextL(C.dl, r.labelX, ly, P.text, T(label), kText, r.right - vw - U(8), U(12));
    TextR(C.dl, r.right, ly, P.text, buf);
    // track
    ImVec2 ta(r.left, ty - U(2.5f)), tb(r.right, ty + U(2.5f));
    if(v==&client_gui::detail::menu_blur)gBlurSliderBounds=ImVec4(ta.x,ty-U(9),tb.x,ty+U(9));
    Btn("##sl", ImVec2(ta.x - U(4), ty - U(9)), ImVec2(tb.x + U(4), ty + U(9)));
    bool active = ImGui::IsItemActive(), hov = ImGui::IsItemHovered();
    if (active)
    {
        float t = ImSaturate((ImGui::GetIO().MousePos.x - ta.x) / (tb.x - ta.x));
        float nv = mn + (mx - mn) * t;
        if (strstr(fmt, "%.0f")) nv = roundf(nv);
        *v = nv;
    }
    float t = ImSaturate((*v - mn) / (mx - mn));
    float kx = ImLerp(ta.x + U(6), tb.x - U(6), t);
    C.dl->AddRectFilled(ta, tb, P.sliderBg, U(2.5f));
    C.dl->AddRectFilled(ta, ImVec2(kx, tb.y), P.accent, U(2.5f));
    float ka = Anim(ImGui::GetID("##k"), (active || hov) ? 1.f : 0.f);
    if (!st.disableShadows) C.dl->AddCircleFilled(ImVec2(kx, ty + U(0.8f)), U(7.5f), IM_COL32(0, 0, 0, 70), 32);
    C.dl->AddCircleFilled(ImVec2(kx, ty), U(6.f + ka * 0.8f), P.knob, 32);
    if (RowRightClicked(r)) OpenContext(label, nullptr, nullptr, v, false, 0, def);
    ImGui::PopID();
    return active;
}

static void KeyBox(const char* id, ImVec2 rc /*right-center*/, int* key, float w = 35.f, float h = 16.f)
{
    ImGui::PushID(id);
    bool listening = gListenKey == key;
    const char* name = KeyName(*key);
    float bw = listening ? U(w) : ImMax(U(w), TextW(name, 16.f) + U(12));
    ImVec2 a(rc.x - bw, rc.y - U(h) * 0.5f), b(rc.x, rc.y + U(h) * 0.5f);
    bool pressed = Btn("##key", a, b);
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, b, hov ? LerpC(P.keyBox, P.textBright, 0.06f) : P.keyBox, U(2));
    if (listening)
    {
        float tt = (float)ImGui::GetTime();
        for (int i = -1; i <= 1; i++)
        {
            float al = 0.55f + 0.45f * sinf(tt * 6.f - i * 0.9f);
            dl->AddCircleFilled(ImVec2(rc.x - bw * 0.5f + i * U(6.5f), rc.y), U(1.9f), WithA(UmbrellaColor(119, 120, 123), al));
        }
        if (hov) ImGui::SetTooltip("%s", T("Press a key... (Esc = none)"));
    }
    else
        TextL(dl, a.x + (bw - TextW(name, 16.f)) * 0.5f, rc.y, P.keyText, name, 16.f);
    if (pressed) gListenKey = listening ? nullptr : key;
    ImGui::PopID();
}

static void RowKey(const char* icon, const char* label, int* key)
{
    ImGui::PushID(label);
    Row r = RowBegin(38.f, icon != nullptr);
    Btn("##row", r.a, r.b, true);
    DrawIcon(C.dl, icon, ImVec2(r.iconX, r.cy), P.accent);
    TextL(C.dl, r.labelX, r.cy, P.text, T(label), kText, r.right - U(44), U(12));
    KeyBox("##kb", ImVec2(r.right, r.cy), key);
    ImGui::PopID();
}

// ---------------------------------------------------------------------------
// Option lists
// ---------------------------------------------------------------------------
static const char* kShowOn[] = { "Enemies", "Allies", "Local" };
static const char* kAlign[] = { "Top", "Bottom", "Left", "Right" };
static const char* kBars[] = { "Health", "Mana" };
static const char* kBindType[] = { "Toggle", "Hold", "Always" };
static const char* kScripts[] = { "Serverside", "Clientside", "Developer" };
static const char* kLang[] = { "en", "ru" };
static const char* kScaleNames[] = { "100", "125", "150", "175", "200" };

struct SideItem { const char* icon; const char* name; };
static SideItem kSide[] = {
    { ICON_FA_JET_FIGHTER, "Aggro Drawer" }, { ICON_FA_BINOCULARS, "Camera" }, { ICON_FA_LIST_UL, "Heroes Overlay" },
    { ICON_FA_TABLE_COLUMNS, "Info Overlay" }, { ICON_FA_BELL, "Notifications" }, { ICON_FA_CIRCLE_UP, "Offscreen" },
    { ICON_FA_CIRCLE_CHEVRON_DOWN, "Radius" }, { ICON_FA_EYE_SLASH, "Show Me More" }, { ICON_FA_EYE, "Visible Settings" },
    { ICON_FA_HURRICANE, "Ward Helper" },
};
struct RailItem { const char* icon; const char* name; };
static RailItem kRailDemo[] = {
    { ICON_FA_STAR, "Favorites" }, { ICON_FA_EARTH_AMERICAS, "World" }, { ICON_FA_USER_GROUP, "Heroes" },
    { ICON_FA_IMAGE, "Info Screen" }, { ICON_FA_DRAGON, "Abilities" }, { ICON_FA_WAND_MAGIC_SPARKLES, "Effects" },
    { ICON_FA_SCREWDRIVER_WRENCH, "Utility" }, { ICON_FA_CODE, "Scripts" }, { ICON_FA_CLOUD, "Cloud" },
};

static RailItem kRail[] = {
 {ICON_FA_CROSSHAIRS,"Combat"},{ICON_FA_PERSON_RUNNING,"Movement"},
 {ICON_FA_IMAGE,"Visuals"},{ICON_FA_USER,"Player"},{ICON_FA_DESKTOP,"Display"},
 {ICON_FA_SCREWDRIVER_WRENCH,"Misc"},{ICON_FA_USER_GROUP,"Friends"},{ICON_FA_CLOUD,"Configs"}
};
static std::unordered_map<weaver::Module*,bool> gEnabled;
static std::unordered_map<weaver::Module*,bool> gEnabledBefore;
static bool gSilentToggle=false;
struct SettingProxy {int integer{};float floating{};bool seen=false;};
static std::unordered_map<weaver::Setting*,SettingProxy> gSettingProxies;
static std::map<std::pair<weaver::ListSetting*,int>,bool> gListProxies;
static std::map<std::string,ImVec4> gDebugBounds;
static int gSelected[9]{};
static std::vector<std::string> gConfigNames;
static std::string gSelectedConfig;
static char gConfigName[97]{};
static bool gNamingConfig=false,gFocusConfigName=false;
static ULONGLONG gConfigRefresh=0;
static void RefreshConfigs(bool force=false){auto now=GetTickCount64();if(force||now-gConfigRefresh>1000){gConfigNames=client_gui::detail::named_configs();gConfigRefresh=now;}}
static float* gExternalColor=nullptr;
static void BeginBackend(){gSilentToggle=client_gui::aim::silent::enabled.load();for(auto* module:weaver::modules::all()){gEnabled[module]=module->enabled();gEnabledBefore[module]=module->enabled();}for(auto& item:gSettingProxies)item.second.seen=false;}
static void EndBackend(){
 if(gSilentToggle!=client_gui::aim::silent::enabled.load())client_gui::aim::silent::set_enabled(gSilentToggle);
 for(auto& item:gEnabled)if(item.second!=gEnabledBefore[item.first])item.first->setEnabled(item.second);
 for(auto& item:gSettingProxies){auto* setting=item.first;auto& proxy=item.second;if(!proxy.seen)continue;
  if(setting->type==weaver::SettingType::Enum){auto* value=static_cast<weaver::EnumSetting*>(setting);if(value->get()!=proxy.integer)value->set(proxy.integer);}
  if(setting->type==weaver::SettingType::Mode){auto* value=static_cast<weaver::ModeSetting*>(setting);if(value->get()!=proxy.integer)value->set(proxy.integer);}
  if(setting->type==weaver::SettingType::Int){auto* value=static_cast<weaver::IntSetting*>(setting);*value->ref=std::clamp(int(std::lround(proxy.floating)),value->min,value->max);}
 }
 for(auto& item:gListProxies)if(item.second!=item.first.first->has(item.first.second))item.first.first->flip(item.first.second);
}
static std::vector<weaver::Module*> PageModules(){
 std::vector<weaver::Module*> out;const weaver::Category categories[]={weaver::Category::Combat,weaver::Category::Movement,weaver::Category::Visuals,weaver::Category::Player,weaver::Category::Display,weaver::Category::Misc,weaver::Category::Friend,weaver::Category::Count};
 for(auto* module:weaver::modules::all())if(gRail>=0&&gRail<7&&module->category()==categories[gRail])out.push_back(module);return out;
}
static void Remember(const char* name,const Row& row){gDebugBounds[name]={row.a.x,row.a.y,row.b.x,row.b.y};}
static bool ActionRow(const char* icon,const char* label,std::function<void()> callback){
 ImGui::PushID(label);Row row=RowBegin(38);Remember(label,row);bool clicked=Btn("##action",row.a,row.b);DrawIcon(C.dl,icon,ImVec2(row.iconX,row.cy),P.accent);TextL(C.dl,row.labelX,row.cy,P.text,T(label),kText,row.right-U(12),U(8));Chevron(C.dl,ImVec2(row.right-U(5),row.cy),P.text);if(clicked)callback();ImGui::PopID();return clicked;
}
static void BackendKey(weaver::Module* module,weaver::BindSetting* setting=nullptr){
 Row row=RowBegin(38);Remember("Keybind",row);DrawIcon(C.dl,ICON_FA_KEYBOARD,ImVec2(row.iconX,row.cy),P.accent);TextL(C.dl,row.labelX,row.cy,P.text,"Keybind");
 int key=setting?setting->ref->load():module->key();bool listening=setting?weaver::binds::captureSetting()==setting:weaver::binds::captureTarget()==module;auto text=listening?std::string("..."):weaver::binds::keyName(key);
 float width=ImMax(U(35),TextW(text.c_str(),13)+U(12));ImVec2 a(row.right-width,row.cy-U(8)),b(row.right,row.cy+U(8));C.dl->AddRectFilled(a,b,P.keyBox,U(3));TextL(C.dl,a.x+U(6),row.cy,P.keyText,text.c_str(),13);
 if(Btn("##backendkey",a,b)){if(setting)weaver::binds::beginCapture(setting);else weaver::binds::beginCapture(module);}
}
// ---------------------------------------------------------------------------
// Global popups: context menu, bind panel, gear popup, bind list
// ---------------------------------------------------------------------------
static void BindPanel()
{
    if (gBindPanelRequest) { ImGui::OpenPopup("##bindpanel"); gBindPanelRequest = false; }
    if (gEditBind < 0 || gEditBind >= (int)gBinds.size()) return;
    ImVec2 pos = gBindPanelPos;
    ImVec2 size(U(311.5f), U(171.f));
    if (PopupBegin("##bindpanel", pos, size, 5.f))
    {
        Bind& bd = gBinds[gEditBind];
        ImVec2 wp = ImGui::GetWindowPos();
        CardBegin(nullptr, wp, size.x, false, 20.f, 0.f, 8.f);
        { Row r = RowBegin(41.f, false); TextL(C.dl, r.labelX, r.cy, P.text, T("Key")); KeyBox("##bk", ImVec2(r.right, r.cy), &bd.key, 35.f, 17.f); }
        {
            Row r = RowBegin(41.f, false); TextL(C.dl, r.labelX, r.cy, P.text, T("Type"));
            ComboBox("##bt", ImVec2(r.right - U(120), r.cy - U(11.5f)), ImVec2(r.right, r.cy + U(11.5f)), kBindType, 3, &bd.type, false);
        }
        {
            Row r = RowBegin(41.f, false);
            Btn("##bv", r.a, r.b);
            if (ImGui::IsItemClicked()) bd.value = !bd.value;
            float t = Anim(ImGui::GetID("bvl"), bd.value ? 1.f : 0.f);
            TextL(C.dl, r.labelX, r.cy, LerpC(P.text, P.textBright, t), T("Value"));
            Toggle(C.dl, ImGui::GetID("##bvt"), r.right, r.cy, bd.value);
        }
        {
            Row r = RowBegin(41.f, false);
            const char* icons[3] = { ICON_FA_TRASH, ICON_FA_EYE, ICON_FA_LIST_UL };
            float xs[3] = { r.left + U(13), (r.left + r.right) * 0.5f, r.right - U(11) };
            for (int i = 0; i < 3; i++)
            {
                ImGui::PushID(i);
                ImVec2 c(xs[i], r.cy);
                bool p = Btn("##f", ImVec2(c.x - U(14), c.y - U(14)), ImVec2(c.x + U(14), c.y + U(14)));
                bool hov = ImGui::IsItemHovered();
                ImU32 col = LerpC(P.text, P.textBright, hov ? 0.6f : 0.f);
                if (i == 1 && !bd.visible) col = P.iconOff;
                Icon(C.dl, (i == 1 && !bd.visible) ? ICON_FA_EYE_SLASH : icons[i], kIcon, c, col);
                if (p)
                {
                    if (i == 0) { gBinds.erase(gBinds.begin() + gEditBind); gEditBind = -1; if (gListenKey) gListenKey = nullptr; ImGui::CloseCurrentPopup(); }
                    else if (i == 1) bd.visible = !bd.visible;
                    else { gBindListRequest = true; ImGui::CloseCurrentPopup(); }
                }
                ImGui::PopID();
                if (gEditBind < 0) break;
            }
        }
        CardEnd();
        PopupEnd();
    }
}

static void ContextMenu()
{
    if (gCtxRequest) { ImGui::OpenPopup("##ctx"); gCtxRequest = false; gEditBind = -1; }
    int bindIdx[16]; int nb = 0;
    for (int i = 0; i < (int)gBinds.size() && nb < 16; i++) if (gBinds[i].path == gCtx.path) bindIdx[nb++] = i;
    int nItems = nb + 4;
    float ih = U(31);
    ImVec2 size(U(159), ih * nItems + U(3.5f) + U(7.5f));
    if (PopupBegin("##ctx", gCtxPos, size, 5.f))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        float y = wp.y + U(3.5f);
        bool panelOpen = ImGui::IsPopupOpen("##bindpanel");
        for (int k = 0; k < nItems; k++)
        {
            ImGui::PushID(k);
            bool isBind = k < nb;
            int act = isBind ? -1 : k - nb; // 0 new, 1 list, 2 copy, 3 reset
            if (act == 3) dl->AddLine(ImVec2(wp.x + U(6), y), ImVec2(wp.x + size.x - U(6), y), P.popupSep, 1.f);
            ImVec2 ia(wp.x + U(6), y + U(4)), ib(wp.x + size.x - U(6), y + ih - U(4));
            bool pressed = Btn("##ci", ImVec2(wp.x, y), ImVec2(wp.x + size.x, y + ih));
            bool hov = ImGui::IsItemHovered();
            bool editing = isBind && gEditBind == bindIdx[k] && panelOpen;
            float ht = Anim(ImGui::GetItemID(), (hov || editing) ? 1.f : 0.f, 20.f);
            ImU32 hl = isBind ? LerpC(P.popup, P.accent, 0.22f) : LerpC(P.popup, P.textBright, 0.05f);
            if (ht > 0.01f) dl->AddRectFilled(ia, ib, WithA(hl, ht), U(4));
            float cy = y + ih * 0.5f;
            ImU32 col = act == 3 ? P.accent : LerpC(P.text, P.textBright, ht * 0.5f);
            const char* icon = nullptr; std::string label;
            if (isBind)
            {
                Bind& bd = gBinds[bindIdx[k]];
                icon = (bd.key == ImGuiKey_None || gListenKey == &bd.key) ? "@rays" : ICON_FA_KEYBOARD;
                label = bd.key == ImGuiKey_None ? T("New Bind") : KeyName(bd.key);
                if (bd.key != ImGuiKey_None) label += std::string("  ·  ") + T(kBindType[bd.type]);
            }
            else if (act == 0) { icon = "@newbind"; label = T("New Bind"); }
            else if (act == 1) { icon = ICON_FA_LIST_UL; label = T("Bind List"); }
            else if (act == 2) { icon = ICON_FA_COPY; label = T("Copy Lua Path"); }
            else { icon = ICON_FA_TRASH_ARROW_UP; label = T("Reset"); }
            DrawIcon(dl, icon, ImVec2(wp.x + U(25), cy), col);
            TextL(dl, wp.x + U(42), cy, col, label.c_str(), kText, wp.x + size.x - U(8), U(10));
            bool openPanel = false;
            if (isBind && (pressed || (hov && gEditBind != bindIdx[k]))) { gEditBind = bindIdx[k]; openPanel = true; }
            if (pressed && act == 0)
            {
                Bind nbd; nbd.path = gCtx.path; nbd.label = gCtx.label; nbd.target = gCtx.b;
                gBinds.push_back(nbd);
                gEditBind = (int)gBinds.size() - 1;
                gListenKey = &gBinds.back().key;
                openPanel = true;
                Log("New bind: " + gCtx.path);
            }
            if (pressed && act == 1) { gBindListRequest = true; ImGui::CloseCurrentPopup(); }
            if (pressed && act == 2) { ImGui::SetClipboardText(gCtx.path.c_str()); Notify(std::string(T("Copied")) + ": " + gCtx.path); ImGui::CloseCurrentPopup(); }
            if (pressed && act == 3)
            {
                if (gCtx.b) *gCtx.b = gCtx.db;
                if (gCtx.i) *gCtx.i = gCtx.di;
                if (gCtx.f) *gCtx.f = gCtx.df;
                Notify(std::string(T("Reset to default")) + ": " + gCtx.label);
                ImGui::CloseCurrentPopup();
            }
            if (openPanel)
            {
                // bind panel: glued to the right of the context menu, aligned with the item
                int idx = isBind ? k : 0;
                gBindPanelPos = ImVec2(wp.x + size.x - U(5.5f), wp.y + U(3.5f) + ih * idx + U(4) - U(8));
                if (gBindPanelPos.x + U(311.5f) > ImGui::GetIO().DisplaySize.x - 4.f) gBindPanelPos.x = wp.x - U(311.5f) + U(5.5f);
                gBindPanelRequest = true;
            }
            y += ih;
            ImGui::PopID();
        }
        BindPanel();
        PopupEnd();
    }
}

static void GearPopup()
{
    if (gGearRequest) { ImGui::OpenPopup("##gear"); gGearRequest = false; }
    if (!gGearCfg) return;
    ImVec2 size(U(300), U(244));
    if (PopupBegin("##gear", ImVec2(gGearAnchor.x - size.x * 0.5f, gGearAnchor.y - size.y * 0.5f), size, 5.f))
    {
        ImVec2 wp = ImGui::GetWindowPos();
        CardBegin(gGearTitle.c_str(), wp, size.x, false, 14.f, 20.5f, 33.5f);
        RowToggle(ICON_FA_PALETTE, "Theme Colors", &gGearCfg->themeColors);
        RowSlider(ICON_FA_UP_RIGHT_AND_DOWN_LEFT_FROM_CENTER, "Size", &gGearCfg->size, 0.f, 72.f, "%.0fpx", 56.f, 19.f, 40.f);
        RowSlider(ICON_FA_DROPLET, "Opacity", &gGearCfg->opacity, 0.f, 100.f, "%.0f%%", 56.f, 19.f, 40.f);
        RowSlider(ICON_FA_ARROW_POINTER, "Hover Opacity", &gGearCfg->hoverOpacity, 0.f, 100.f, "%.0f%%", 56.f, 19.f, 40.f);
        CardEnd();
        PopupEnd();
    }
}

static void BindListPopup()
{
    if (gBindListRequest) { ImGui::OpenPopup("##bindlist"); gBindListRequest = false; }
    int n = (int)gBinds.size();
    float rowh = U(34);
    ImVec2 size(U(420), U(46) + ImMax(1, n) * rowh + U(10));
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    if (PopupBegin("##bindlist", ImVec2(ds.x * 0.5f - size.x * 0.5f, ds.y * 0.5f - size.y * 0.5f), size, 6.f))
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        Icon(dl, ICON_FA_LIST_UL, kIcon, ImVec2(wp.x + U(22), wp.y + U(22)), P.accent);
        TextL(dl, wp.x + U(40), wp.y + U(22), P.textBright, T("Bind List"));
        {
            ImVec2 c(wp.x + size.x - U(20), wp.y + U(22));
            bool p = Btn("##close", ImVec2(c.x - U(10), c.y - U(10)), ImVec2(c.x + U(10), c.y + U(10)));
            Icon(dl, ICON_FA_XMARK, 15.f, c, ImGui::IsItemHovered() ? P.textBright : P.text);
            if (p) ImGui::CloseCurrentPopup();
        }
        dl->AddLine(ImVec2(wp.x, wp.y + U(44)), ImVec2(wp.x + size.x, wp.y + U(44)), P.popupSep);
        if (n == 0) TextL(dl, wp.x + U(20), wp.y + U(44) + rowh * 0.5f + U(4), P.title, T("No binds yet"));
        for (int i = 0; i < n; i++)
        {
            Bind& b = gBinds[i];
            float cy = wp.y + U(48) + rowh * (i + 0.5f);
            ImU32 dot = (b.target && *b.target) ? P.accent : P.iconOff;
            dl->AddCircleFilled(ImVec2(wp.x + U(22), cy), U(3.5f), dot);
            TextL(dl, wp.x + U(36), cy, P.text, b.label.c_str(), 16.f, wp.x + size.x - U(150), U(12));
            std::string k = std::string(KeyName(b.key)) + "  " + T(kBindType[b.type]);
            TextR(dl, wp.x + size.x - U(20), cy, P.textBright, k.c_str(), 16.f);
        }
        PopupEnd();
    }
}

static void ColorPickPopup()
{
    if (gColorPickRequest) { ImGui::OpenPopup("##colorpick"); gColorPickRequest = false; }
    ImVec2 size(U(230), U(250));
    ImVec2 pos = gColorPickPos;
    if (PopupBegin("##colorpick", pos, size, 5.f))
    {
        ImVec2 wp = ImGui::GetWindowPos();
        TextL(ImGui::GetWindowDrawList(), wp.x + U(12), wp.y + U(16), P.title, T("Custom color"));
        ImGui::SetCursorScreenPos(ImVec2(wp.x + U(12), wp.y + U(30)));
        PushSizedFont(FText, U(13));
        ImGui::SetNextItemWidth(size.x - U(24));
        if (ImGui::ColorPicker3("##cp", gExternalColor?gExternalColor:&st.customAccent.x, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueBar))
        {
            if(!gExternalColor){st.theme = 6;BuildPalette(st.theme, ImGui::ColorConvertFloat4ToU32(st.customAccent));}
        }
        PopSizedFont();
        PopupEnd();
    }
}

static void GlobalPopups()
{
    ContextMenu();
    GearPopup();
    BindListPopup();
    ColorPickPopup();
}

// ---------------------------------------------------------------------------
// Logo
// ---------------------------------------------------------------------------
static void Logo(ImDrawList* dl, ImVec2 c, float r,ImU32 color=IM_COL32_WHITE)
{
    if(!FLogo)return;
    const char* text="\xee\xa4\x80";
    float size=r*2;
    auto* glyph=FLogo->FindGlyphNoFallback(0xe900);if(!glyph)return;
    float scale=size/FLogo->FontSize;
    ImVec2 pos(c.x-(glyph->X0+glyph->X1)*scale*.5f,c.y-(glyph->Y0+glyph->Y1)*scale*.5f);
    dl->AddText(FLogo,size,pos,color,text);
}

// ---------------------------------------------------------------------------
// Main menu window
// ---------------------------------------------------------------------------
static void HeroesOverlayPage(float cx, float cy, float cw)
{
    float gapX = U(13), gapY = U(14.5f);
    float colW = (cw - gapX) * 0.5f;
    float lx = cx, rx = cx + colW + gapX;

    float h1, h2;
    CardBegin("Items Overlay", ImVec2(lx, cy), colW);
    RowToggle(ICON_FA_CHECK, "Enable", &st.itemsEnable, Gear("items.enable"));
    {
        ImGui::PushID("Settings");
        Row r = RowBegin(38.f);
        Btn("##row", r.a, r.b, true);
        DrawIcon(C.dl, ICON_FA_SLIDERS, ImVec2(r.iconX, r.cy), P.accent);
        TextL(C.dl, r.labelX, r.cy, P.text, T("Settings"));
        GearButton("##gear", ImVec2(r.right - U(12.5f), r.cy), Gear("items.settings"), "Items Overlay");
        ImGui::PopID();
    }
    RowCombo(ICON_FA_PERSON_CIRCLE_QUESTION, "Show On", &st.itemsShowOn, kShowOn, 3, true);
    RowCombo(ICON_FA_ALIGN_LEFT, "Align", &st.itemsAlign, kAlign, 4, false, Gear("items.align"));
    h1 = CardEnd();

    CardBegin("Skills Overlay", ImVec2(rx, cy), colW);
    RowToggle(ICON_FA_CHECK, "Enable", &st.skillsEnable, Gear("skills.enable"));
    RowToggle("@ooo", "Minified", &st.skillsMinified);
    RowCombo(ICON_FA_PERSON_CIRCLE_QUESTION, "Show On", &st.skillsShowOn, kShowOn, 3, true);
    RowCombo(ICON_FA_ALIGN_LEFT, "Align", &st.skillsAlign, kAlign, 4, false, Gear("skills.align"));
    h2 = CardEnd();

    float y2 = cy + ImMax(h1, h2) + gapY;
    CardBegin("Modifiers Overlay", ImVec2(lx, y2), colW);
    RowToggle(ICON_FA_CHECK, "Enable", &st.modEnable, Gear("mod.enable"));
    RowCombo(ICON_FA_PERSON_CIRCLE_QUESTION, "Show On", &st.modShowOn, kShowOn, 3, true);
    RowCombo(ICON_FA_ALIGN_LEFT, "Align", &st.modAlign, kAlign, 4, false, Gear("mod.align"));
    h1 = CardEnd();

    CardBegin("Bars Overlay", ImVec2(rx, y2), colW);
    RowToggle(ICON_FA_CHECK, "Enable", &st.barsEnable);
    RowCombo(ICON_FA_TOGGLE_ON, "Custom Bars", &st.barsCustom, kBars, 2, false);
    RowToggle("@exp", "Experience", &st.barsExp, Gear("bars.exp"));
    h2 = CardEnd();

    float y3 = y2 + ImMax(h1, h2) + gapY;
    CardBegin("Extra Settings", ImVec2(lx, y3), cw);
    RowSlider(ICON_FA_UP_RIGHT_AND_DOWN_LEFT_FROM_CENTER, "OnHover Radius", &st.hoverRadius, 80.f, 1000.f, "%.0fpx");
    CardEnd();
}

static void EmptyPage(float cx, float cy, float cw, const char* name)
{
    CardBegin(name, ImVec2(cx, cy), cw);
    Row r = RowBegin(48.f, true);
    DrawIcon(C.dl, ICON_FA_CIRCLE_CHEVRON_DOWN, ImVec2(r.iconX, r.cy), P.iconOff);
    TextL(C.dl, r.labelX, r.cy, P.text, T("This module has no options yet."));
    CardEnd();
}

static void BackendContent(float cx,float cy,float cw){
 if(gRail==7){
  RefreshConfigs();CardBegin(gSelectedConfig.empty()?"Configuration":gSelectedConfig.c_str(),ImVec2(cx,cy),cw);
  ActionRow(ICON_FA_FLOPPY_DISK,"Save configuration",[]{gNamingConfig=true;gFocusConfigName=true;gConfigName[0]=0;});
  if(gNamingConfig){Row row=RowBegin(40);ImGui::SetCursorScreenPos({row.left,row.cy-U(12)});PushSizedFont(FText,U(15));ImGui::SetNextItemWidth(row.right-row.left);
   if(gFocusConfigName){ImGui::SetKeyboardFocusHere();gFocusConfigName=false;}
   bool enter=ImGui::InputTextWithHint("##config_name","Название конфига",gConfigName,sizeof(gConfigName),ImGuiInputTextFlags_EnterReturnsTrue);PopSizedFont();
   auto save=[](){std::string error;if(client_gui::detail::save_named_config(gConfigName,error)){gSelectedConfig=gConfigName;gNamingConfig=false;RefreshConfigs(true);Notify("Конфиг сохранён: "+gSelectedConfig);}else Notify(error);};
   if(enter)save();ActionRow(ICON_FA_CHECK,"Сохранить с этим именем",save);
  }
  if(!gSelectedConfig.empty()){
   ActionRow(ICON_FA_ROTATE_RIGHT,"Загрузить выбранный конфиг",[]{std::string error;if(client_gui::detail::load_named_config(gSelectedConfig,error))Notify("Конфиг загружен: "+gSelectedConfig);else Notify(error);});
   ActionRow(ICON_FA_FLOPPY_DISK,"Обновить выбранный конфиг",[]{std::string error;if(client_gui::detail::save_named_config(gSelectedConfig,error))Notify("Конфиг обновлён: "+gSelectedConfig);else Notify(error);});
  }
  CardEnd();return;
 }
 auto modules=PageModules();if(modules.empty()){EmptyPage(cx,cy,cw,kRail[gRail].name);return;}
 gSelected[gRail]=std::clamp(gSelected[gRail],0,int(modules.size()-1));auto* module=modules[gSelected[gRail]];
 ImGui::SetCursorScreenPos(ImVec2(cx,cy));ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,U(4));ImGui::PushStyleColor(ImGuiCol_ChildBg,IM_COL32(0,0,0,0));
 ImGui::BeginChild("##module_content",ImVec2(cw,U(482)),false,ImGuiWindowFlags_NoBackground);ImGui::PopStyleColor();ImGui::PopStyleVar(2);
 auto origin=ImGui::GetCursorScreenPos();float width=(cw-U(13))*0.5f;bool preview=std::string(module->name())=="PlayerESP"||std::string(module->name())=="SkinChanger";
 std::vector<weaver::Setting*> settings;for(auto& setting:module->settings())if(!setting->visible||setting->visible())settings.push_back(setting.get());
 size_t split=preview?settings.size():(settings.size()+1)/2;
 auto rows=[&](size_t begin,size_t end){
  for(size_t index=begin;index<end;++index){auto* setting=settings[index];ImGui::PushID(setting);auto& proxy=gSettingProxies[setting];proxy.seen=true;
   switch(setting->type){
    case weaver::SettingType::Bool:{auto* value=static_cast<weaver::BoolSetting*>(setting);RowToggle(ICON_FA_CHECK,setting->name,value->ref);break;}
    case weaver::SettingType::Float:{auto* value=static_cast<weaver::FloatSetting*>(setting);RowSlider(ICON_FA_SLIDERS,setting->name,value->ref,value->min,value->max,value->format);break;}
    case weaver::SettingType::Int:{auto* value=static_cast<weaver::IntSetting*>(setting);proxy.floating=float(*value->ref);RowSlider(ICON_FA_SLIDERS,setting->name,&proxy.floating,float(value->min),float(value->max),"%.0f");break;}
    case weaver::SettingType::Enum:{auto* value=static_cast<weaver::EnumSetting*>(setting);proxy.integer=value->get();RowCombo(ICON_FA_LIST,setting->name,&proxy.integer,value->options.data(),int(value->options.size()),false);break;}
    case weaver::SettingType::Mode:{auto* value=static_cast<weaver::ModeSetting*>(setting);proxy.integer=value->get();RowCombo(ICON_FA_LIST,setting->name,&proxy.integer,value->options.data(),int(value->options.size()),false);break;}
    case weaver::SettingType::List:{auto* value=static_cast<weaver::ListSetting*>(setting);for(int i=0;i<int(std::min<size_t>(32,value->options.size()));++i){bool& checked=gListProxies[{value,i}];checked=value->has(i);RowToggle(ICON_FA_CHECK,value->options[i],&checked);}break;}
    case weaver::SettingType::Bind:BackendKey(module,static_cast<weaver::BindSetting*>(setting));break;
   }
   if(ImGui::IsItemHovered()&&setting->description&&setting->description[0])ImGui::SetTooltip("%s",setting->description);ImGui::PopID();
  }
 };
 ImGui::PushID(module);CardBegin(module->name(),origin,width);RowToggle(ICON_FA_POWER_OFF,"Enable",&gEnabled[module]);BackendKey(module);
 if(std::string(module->name())=="AimBot"){
  gDebugBounds["aim:silent"]={C.x,C.cur,C.x+C.w,C.cur+U(38)};
  if(RowToggle(ICON_FA_CROSSHAIRS,"Silent",&gSilentToggle))client_gui::aim::silent::set_enabled(gSilentToggle);
  Row status=RowBegin(28,false);TextL(C.dl,status.labelX,status.cy,P.text,client_gui::aim::silent::status_text(),kText,status.right,U(8));
  if(ImGui::IsMouseHoveringRect(status.a,status.b))ImGui::SetTooltip("%s",client_gui::aim::silent::status_text());
 }
 rows(0,split);
 if(std::string(module->name())=="FastShoot"){
  Row row=RowBegin(48,false);TextL(C.dl,row.labelX,row.cy,P.text,"Сервер ограничивает темп стрельбы",kText,row.right,U(8));
  if(ImGui::IsMouseHoveringRect(row.a,row.b))ImGui::SetTooltip("Локальное изменение темпа и числа пуль отключено: сервер не принимал дополнительные выстрелы.");
 }
 if(std::string(module->name())=="HitSound")ActionRow(ICON_FA_VOLUME_HIGH,"Preview sound",[]{client_gui::hit_feedback::preview();});
 if(std::string(module->name())=="PlayerESP")ActionRow(ICON_FA_PALETTE,"Color",[]{gExternalColor=client_gui::detail::esp_color;gColorPickPos=ImGui::GetIO().MousePos;gColorPickRequest=true;});
 if(std::string(module->name())=="Friends"){
  static char nickname[64]{};Row row=RowBegin(40);ImGui::SetCursorScreenPos(ImVec2(row.left,row.cy-U(12)));PushSizedFont(FText,U(15));ImGui::SetNextItemWidth(row.right-row.left);ImGui::InputTextWithHint("##friend","Nickname",nickname,sizeof(nickname));PopSizedFont();
  ActionRow(ICON_FA_PLUS,"Add friend",[]{if(client_gui::friends::add(nickname))nickname[0]=0;});auto names=client_gui::friends::names;for(auto name:names)ActionRow(ICON_FA_XMARK,name.c_str(),[name]{auto& list=client_gui::friends::names;list.erase(std::remove(list.begin(),list.end(),name),list.end());});
 }
 float left=CardEnd();
 CardBegin(preview?"Preview":"Settings",ImVec2(origin.x+width+U(13),origin.y),width,std::string(module->name())!="SkinChanger");
 if(preview){float height=std::string(module->name())=="PlayerESP"?422:260;float x=C.x+(width-U(220))*0.5f;float y=C.cur;
  if(std::string(module->name())=="PlayerESP")client_gui::skeet_native::draw_player_preview(x,y,S);else client_gui::skeet_native::draw_item_preview(x,y,S);C.cur+=U(height)+U(10);
 }else rows(split,settings.size());
 if(std::string(module->name())=="AimBot"&&client_gui::detail::aim_predict){
  const char* text=client_gui::prediction::status_text();Row row=RowBegin(30,false);TextL(C.dl,row.labelX,row.cy,P.text,text,kText,row.right,U(8));
  if(ImGui::IsMouseHoveringRect(row.a,row.b))ImGui::SetTooltip("%s",text);
  auto result=client_gui::prediction::diagnostic();
  if(result.flight_seconds>0){char text[160]{};std::snprintf(text,sizeof(text),"%.0f м · полёт %.0f мс · сеть %.0f мс",result.distance,result.flight_seconds*1000,result.network_seconds*1000);Row numbers=RowBegin(28,false);TextL(C.dl,numbers.labelX,numbers.cy,P.text,text,kText,numbers.right,U(8));}
 }
 float right=CardEnd();ImGui::PopID();
 ImGui::SetCursorScreenPos(ImVec2(origin.x,origin.y+ImMax(left,right)));ImGui::Dummy(ImVec2(cw,U(2)));ImGui::EndChild();
}
struct ModuleIconEntry {const char* name;const char* glyph;};
static const ModuleIconEntry kModuleIcons[]={
 {"PlayerESP",ICON_FA_STREET_VIEW},
 {"NoFall",ICON_FA_PARACHUTE_BOX},
 {"ClickGui",ICON_FA_SLIDERS},
 {"Arrows",ICON_FA_LOCATION_ARROW},
 {"ArrayList",ICON_FA_LIST_UL},
 {"AimBot",ICON_FA_BULLSEYE},
 {"Zoom",ICON_FA_MAGNIFYING_GLASS_PLUS},
 {"Watermark",ICON_FA_SIGNATURE},
 {"Keybinds",ICON_FA_KEYBOARD},
 {"Status",ICON_FA_HEART_PULSE},
 {"TargetHUD",ICON_FA_ADDRESS_CARD},
 {"Hands",ICON_FA_HAND},
 {"NoRender",ICON_FA_EYE_SLASH},
 {"NoRecoil",ICON_FA_ARROWS_TO_DOT},
 {"ScreenWalk",ICON_FA_PERSON_WALKING},
 {"FullBright",ICON_FA_SUN},
 {"ViewModel",ICON_FA_CUBE},
 {"Particles",ICON_FA_WAND_MAGIC_SPARKLES},
 {"Timer",ICON_FA_STOPWATCH},
 {"FastLoot",ICON_FA_BOX_OPEN},
 {"AutoArmor",ICON_FA_SHIELD_HALVED},
 {"FreeCum",ICON_FA_VIDEO},
 {"Ambience",ICON_FA_CLOUD_MOON},
 {"FovChanger",ICON_FA_EXPAND},
 {"AutoSprint",ICON_FA_PERSON_RUNNING},
 {"Saturation",ICON_FA_DROPLET},
 {"AspectRatio",ICON_FA_ARROWS_LEFT_RIGHT},
 {"WorldESP",ICON_FA_EARTH_AMERICAS},
 {"Friends",ICON_FA_USER_GROUP},
 {"HitSound",ICON_FA_VOLUME_HIGH},
 {"Crosshair",ICON_FA_CROSSHAIRS},
 {"SkinChanger",ICON_FA_PALETTE},
};
static const char* ModuleIcon(const weaver::Module* module){
 for(const auto& entry:kModuleIcons)if(std::strcmp(entry.name,module->name())==0)return entry.glyph;
 return ICON_FA_PUZZLE_PIECE;
}
static void BackendSidebar(){
 if(gRail==7){
  RefreshConfigs();std::string query=Lower(gSearch);ImGui::SetCursorScreenPos(Pt(60,60));ImGui::BeginChild("##saved_configs",ImVec2(U(143),U(485)),false,ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoScrollbar);
  ImVec2 origin=ImGui::GetCursorScreenPos();int visible=0;
  for(auto& name:gConfigNames){if(!query.empty()&&Lower(name).find(query)==std::string::npos)continue;ImGui::PushID(name.c_str());float cy=origin.y+U(16.5f+33.f*visible);ImVec2 a(origin.x,cy-U(13.75f)),b(origin.x+U(140),cy+U(13.75f));
   if(Btn("##config",a,b))gSelectedConfig=name;bool selected=name==gSelectedConfig;
   if(selected||ImGui::IsItemHovered())ImGui::GetWindowDrawList()->AddRectFilled(a,b,WithA(P.sel,selected?1.f:.5f),U(3.5f));
   ImU32 color=selected?P.accent:P.sideText;DrawIcon(ImGui::GetWindowDrawList(),ICON_FA_FLOPPY_DISK,{origin.x+U(15.5f),cy},color,16);TextL(ImGui::GetWindowDrawList(),origin.x+U(33.5f),cy,color,name.c_str(),kText,b.x-U(5),U(13));++visible;ImGui::PopID();
  }
  ImGui::SetCursorScreenPos({origin.x,origin.y+U(33.f*visible)});ImGui::Dummy({U(140),1});ImGui::EndChild();return;
 }
 auto modules=PageModules();std::string query=Lower(gSearch);int visible=0;
 ImGui::SetCursorScreenPos(Pt(60,60));ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));ImGui::BeginChild("##sidebar_modules",ImVec2(U(143),U(485)),false,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoBackground);ImGui::PopStyleVar();
 ImVec2 origin=ImGui::GetCursorScreenPos();
 for(size_t i=0;i<modules.size();++i){auto* module=modules[i];if(!query.empty()&&Lower(module->name()).find(query)==std::string::npos)continue;ImGui::PushID(module);float cy=origin.y+U(16.5f+33.f*visible);ImVec2 a(origin.x,cy-U(13.75f)),b(origin.x+U(140),cy+U(13.75f));
  if(Btn("##side",a,b))gSelected[gRail]=int(i);bool hovered=ImGui::IsItemHovered();if(hovered)ImGui::SetTooltip("%s",module->description());
  float selected=Anim(ImGui::GetItemID(),gSelected[gRail]==int(i)?1.f:0.f);float hover=Anim(ImGui::GetItemID()+1,hovered?1.f:0.f);if(selected>0.01f||hover>0.01f)ImGui::GetWindowDrawList()->AddRectFilled(a,b,WithA(P.sel,ImMax(selected,hover*0.5f)),U(3.5f));
  ImU32 color=LerpC(LerpC(P.sideText,P.textBright,hover*0.35f),P.accent,selected);DrawIcon(ImGui::GetWindowDrawList(),ModuleIcon(module),ImVec2(origin.x+U(15.5f),cy),color,16);TextL(ImGui::GetWindowDrawList(),origin.x+U(33.5f),cy,color,module->name(),kText,b.x-U(5),U(13));gDebugBounds[std::string("module:")+module->name()]={a.x,a.y,b.x,b.y};++visible;ImGui::PopID();
 }
 ImGui::SetCursorScreenPos(ImVec2(origin.x,origin.y+U(33.f*visible)));ImGui::Dummy(ImVec2(U(140),1));ImGui::EndChild();
}
static void MenuWindow()
{
    ImVec2 size(U(838), U(559));
    ImGui::SetNextWindowPos(gMenuPos, gPosSet ? ImGuiCond_Always : ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##umbrella_menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    O = ImGui::GetWindowPos();
    gMenuPos = O;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float R = U(6);
    ImVec2 A = O, B(O.x + size.x, O.y + size.y);

    // frame
    Shadow(dl, A, B, R, 1.4f);
    // Draw content separately so it cannot cover the scene behind the sidebar.
    dl->AddRectFilled(Pt(211.5f,0),B,P.content,R,ImDrawFlags_RoundCornersRight);
    dl->PushClipRect(A,Pt(211.5f,559),true);
    client_gui::island_blur::capture_before(dl);
    client_gui::island_blur::panel(dl,A,Pt(211.5f,559),R,U(10));
    dl->PopClipRect();
    dl->AddRectFilled(A,Pt(49,559),WithA(P.rail,.72f),R,ImDrawFlags_RoundCornersLeft);
    dl->AddRectFilled(Pt(49,0),Pt(211.5f,559),WithA(P.side,.68f));
    dl->AddLine(Pt(49, 0), Pt(49, 559), P.border1, 1.f);
    dl->AddLine(Pt(211.5f, 0), Pt(211.5f, 559), P.border2, 1.f);
    dl->AddRect(A, B, P.outer, R, 0, 1.f);

    const RailItem* rails=gDemo?kRailDemo:kRail;
    // ---------------- rail
    Logo(dl, Pt(24.5f, 25.f), U(15.f));
    for (int i = 0; i < (gDemo?9:8); i++)
    {
        ImGui::PushID(i);
        ImVec2 c = Pt(24.5f, 75.5f + 42.f * i);
        ImVec2 a(c.x - U(17.5f), c.y - U(16.25f)), b(c.x + U(17.5f), c.y + U(16.25f));
        bool pressed = Btn("##rail", a, b);
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetTooltip("%s", T(rails[i].name));
        if (pressed) { gRail = i; gPage = (i == 3) ? 2 : 0; }
        float s = Anim(ImGui::GetItemID(), gRail == i ? 1.f : 0.f);
        float hv = Anim(ImGui::GetItemID() + 1, hov ? 1.f : 0.f);
        if (s > 0.01f || hv > 0.01f) dl->AddRectFilled(a, b, WithA(P.sel, ImMax(s, hv * 0.6f)), U(4));
        if (s > 0.01f) dl->AddRectFilled(ImVec2(O.x + U(2.5f), c.y - U(6) * s), ImVec2(O.x + U(4.5f), c.y + U(6) * s), P.accent, U(1));
        DrawIcon(dl, rails[i].icon, c, LerpC(P.railIcon, P.accent, s), 16.f);
        ImGui::PopID();
    }
    {
        ImVec2 c = Pt(24.5f, 559 - 32.5f);
        bool pressed = Btn("##railgear", ImVec2(c.x - U(17.5f), c.y - U(16)), ImVec2(c.x + U(17.5f), c.y + U(16)));
        float hv = Anim(ImGui::GetItemID(), (ImGui::IsItemHovered() || gSettingsOpen) ? 1.f : 0.f);
        if (pressed) gSettingsOpen = !gSettingsOpen;
        DrawIcon(dl, ICON_FA_GEAR, c, LerpC(P.railIcon, P.textBright, hv), 16.f);
    }

    // ---------------- sidebar
    const char* catName = rails[gRail].name;
    TextL(dl, Pt(66, 0).x, Pt(0, 34).y, P.sideText, T(catName));
    if (!gDemo)BackendSidebar();
    else if (gRail == 3)
    {
        std::string q = Lower(gSearch);
        int vis = 0;
        for (int i = 0; i < 10; i++)
        {
            if (!q.empty() && Lower(T(kSide[i].name)).find(q) == std::string::npos && Lower(kSide[i].name).find(q) == std::string::npos) continue;
            ImGui::PushID(i);
            float cy = 76.5f + 33.f * vis;
            ImVec2 a = Pt(60.5f, cy - 13.75f), b = Pt(200.5f, cy + 13.75f);
            bool pressed = Btn("##side", a, b);
            bool hov = ImGui::IsItemHovered();
            if (pressed) gPage = i;
            float s = Anim(ImGui::GetItemID(), gPage == i ? 1.f : 0.f);
            float hv = Anim(ImGui::GetItemID() + 1, hov ? 1.f : 0.f);
            if (s > 0.01f || hv > 0.01f) dl->AddRectFilled(a, b, WithA(P.sel, ImMax(s, hv * 0.5f)), U(3.5f));
            if (s > 0.01f) dl->AddRectFilled(Pt(53.5f, cy - 6 * s), Pt(55.5f, cy + 6 * s), P.accent, U(1));
            ImU32 col = LerpC(LerpC(P.sideText, P.textBright, hv * 0.35f), P.accent, s);
            DrawIcon(dl, kSide[i].icon, Pt(76, cy), col, 16.f);
            TextL(dl, Pt(94, 0).x, Pt(0, cy).y, col, T(kSide[i].name), kText, Pt(195, 0).x, U(13));
            ImGui::PopID();
            vis++;
        }
    }

    // ---------------- header
    auto pageModules=PageModules();
    const char* pageName = gDemo?(gRail==3?kSide[gPage].name:rails[gRail].name):(!pageModules.empty()?pageModules[std::clamp(gSelected[gRail],0,int(pageModules.size()-1))]->name():rails[gRail].name);
    {
        float x = Pt(222, 0).x, cy = Pt(0, 34).y;
        TextL(dl, x, cy, P.crumb, T("Main")); x += TextW(T("Main")) + U(9);
        TextL(dl, x, cy, P.crumb, "/"); x += TextW("/") + U(10);
        TextL(dl, x, cy, P.accent, T(pageName));
        Icon(dl, ICON_FA_BOOK, kIcon, Pt(572, 34), P.hdrIcon);
        Icon(dl, ICON_FA_CLOUD, kIcon, Pt(595, 34.5f), P.hdrIcon);
        ImVec2 sa = Pt(614, 20.5f), sb = Pt(827, 48);
        dl->AddRectFilled(sa, sb, P.card, U(4));
        dl->AddRect(sa, sb, P.searchBorder, U(4), 0, 1.f);
        Icon(dl, ICON_FA_MAGNIFYING_GLASS, kIcon, Pt(628.5f, 34), P.placeholder);
        ImGui::SetCursorScreenPos(ImVec2(Pt(641.5f, 0).x, sa.y));
        PushSizedFont(FText, U(kText));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, (sb.y - sa.y - U(kText)) * 0.5f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, P.text);
        ImGui::PushStyleColor(ImGuiCol_TextDisabled, P.placeholder);
        ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, WithA(P.accent, 0.35f));
        ImGui::SetNextItemWidth(sb.x - U(8) - Pt(641.5f, 0).x);
        ImGui::InputTextWithHint("##search", T("Search"), gSearch, sizeof(gSearch));
        ImGui::PopStyleColor(6);
        ImGui::PopStyleVar(2);
        PopSizedFont();
    }

    // ---------------- content
    float cx = Pt(222, 0).x, cy = Pt(0, 64).y, cw = U(827 - 222);
    if(!gDemo)BackendContent(cx,cy,cw);
    else if (gRail == 3 && gPage == 2) HeroesOverlayPage(cx, cy, cw);
    else EmptyPage(cx, cy, cw, pageName);

    GlobalPopups();
    ImGui::End();
}

// ---------------------------------------------------------------------------
// Settings window
// ---------------------------------------------------------------------------
static void SettingsWindow()
{
    ImVec2 size(U(323), U(727));
    ImGui::SetNextWindowPos(gSettingsPos, gPosSet ? ImGuiCond_Always : ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##umbrella_settings", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    O = ImGui::GetWindowPos();
    gSettingsPos = O;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 A = O, B(O.x + size.x, O.y + size.y);
    Shadow(dl, A, B, U(6), 1.4f);
    dl->AddRectFilled(A, B, P.win, U(6));
    dl->AddRect(A, B, P.winBorder, U(6), 0, 1.f);
    // title bar
    DrawIcon(dl, "@folder", Pt(14.5f, 14.5f), P.text, 15.f);
    TextL(dl, Pt(26, 0).x, Pt(0, 15).y, LerpC(P.text, P.textBright, 0.3f), T("Settings"));
    {
        ImVec2 c = Pt(312, 14.5f);
        bool p = Btn("##close", ImVec2(c.x - U(10), c.y - U(10)), ImVec2(c.x + U(10), c.y + U(10)));
        Icon(dl, ICON_FA_XMARK, 15.f, c, ImGui::IsItemHovered() ? P.textBright : P.text);
        if (p) gSettingsOpen = false;
    }
    dl->AddLine(Pt(0, 27), Pt(323, 27), P.winBorder, 1.f);

    float cw = U(294);
    CardBegin("Main", Pt(14.5f, 41.5f), cw);
    if(gDemo)RowKey(ICON_FA_BOX_OPEN,"Menu Bind",&st.menuKey);else if(auto* menu=weaver::modules::find("ClickGui"))BackendKey(menu);
    RowKey(ICON_FA_ROTATE_RIGHT, "Reload Bind", &st.reloadKey);
    RowToggle(ICON_FA_FILE_PEN, "Log Window", &st.logWindow, Gear("settings.log"));
    RowToggle(ICON_FA_UMBRELLA_BEACH,"Watermark",&client_gui::detail::watermark_on);
    RowToggle(ICON_FA_KEYBOARD,"Keybind HUD",&client_gui::detail::keybinds_on);
    if (RowCombo(ICON_FA_LANGUAGE, "Language", &st.lang, kLang, 2, false)) gLang = st.lang;
    RowSlider(ICON_FA_CLOCK, "Animation Duration", &st.animDur, 10.f, 250.f, "%.0f%%", 55.f, 18.f, 39.f);

    float h = CardEnd();

    CardBegin("Visual", Pt(14.5f, 41.5f) + ImVec2(0, h + U(14.5f)), cw);
    RowSlider("@drop", "Menu Blur Factor", &client_gui::detail::menu_blur, 0.f, 1.f, "%.2f", 54.5f, 18.f, 38.5f);
    RowToggle(ICON_FA_CIRCLE_HALF_STROKE, "Disable Shadows", &st.disableShadows);
    if(RowCombo(ICON_FA_EXPAND,"Menu Scale",&st.scaleIdx,kScaleNames,5,false))gFontsDirty=true;

    {
        ImGui::PushID("notif");
        Row r = RowBegin(38.f);
        bool p = Btn("##row", r.a, r.b);
        bool hov = ImGui::IsItemHovered();
        DrawIcon(C.dl, ICON_FA_BELL, ImVec2(r.iconX, r.cy), P.accent);
        TextL(C.dl, r.labelX, r.cy, P.text, T("Notifications"));
        Icon(C.dl, ICON_FA_BARS, 15.f, ImVec2(r.right - U(7), r.cy), hov ? P.textBright : LerpC(P.text, P.textBright, 0.25f));
        if (p) Notify(T("Notifications are enabled"));
        ImGui::PopID();
    }
    {
        ImGui::PushID("theme");
        Row r = RowBegin(45.f, false);
        TextL(C.dl, r.labelX, r.cy - U(1.5f), P.text, T("Theme"));
        for (int i = 0; i < 7; i++)
        {
            ImGui::PushID(i);
            ImVec2 c(O.x + U(98.5f + 22.f * i), r.cy);
            bool p = Btn("##sw", ImVec2(c.x - U(10), c.y - U(10)), ImVec2(c.x + U(10), c.y + U(10)));
            bool hov = ImGui::IsItemHovered();
            bool sel = st.theme == i;
            float sa = Anim(ImGui::GetItemID(), sel ? 1.f : 0.f);
            float ha = Anim(ImGui::GetItemID() + 7, hov ? 1.f : 0.f);
            if (i < 6)
            {
                ThemeDef& td = gThemes[i];
                C.dl->AddCircleFilled(c, U(7.5f + ha * 0.5f), td.swatchBg, 32);
                if (sa > 0.01f) C.dl->AddCircle(c, U(9.f), WithA(td.accent, sa), 40, U(1.3f));
                C.dl->AddCircleFilled(c, U(4.3f), td.accent, 24);
                if (p) { st.theme = i; BuildPalette(st.theme, 0); }
            }
            else
            {
                C.dl->AddCircleFilled(c, U(8.f), LerpC(UmbrellaColor(36, 36, 36), UmbrellaColor(50, 50, 50), ha), 32);
                if (sa > 0.01f) C.dl->AddCircle(c, U(9.5f), WithA(ImGui::ColorConvertFloat4ToU32(st.customAccent), sa), 40, U(1.3f));
                Icon(C.dl, ICON_FA_PLUS, 11.f, c, UmbrellaColor(175, 175, 175));
                if (p)
                {
                    gExternalColor=nullptr;gColorPickPos = ImVec2(c.x - U(115), c.y + U(14));
                    gColorPickRequest = true;
                }
            }
            if (hov) ImGui::SetTooltip("%s", i == 6 ? T("Custom color") : T("Theme"));
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    CardEnd();

    GlobalPopups();
    ImGui::End();
}

// ---------------------------------------------------------------------------
// Extras: log window, binds island, toasts, backdrop
// ---------------------------------------------------------------------------
static void LogWindow()
{
    ImVec2 size(U(360), U(220));
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - size.x - U(20), ImGui::GetIO().DisplaySize.y - size.y - U(20)), ImGuiCond_FirstUseEver);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::Begin("##umbrella_log", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    O = ImGui::GetWindowPos();
    GearCfg* g = Gear("settings.log");
    float alpha = g->opacity / 100.f;
    if (ImGui::IsWindowHovered()) alpha = ImMax(alpha, g->hoverOpacity / 100.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    int v0 = dl->VtxBuffer.Size;
    ImVec2 A = O, B(O.x + size.x, O.y + size.y);
    dl->AddRectFilled(A, B, P.win, U(6));
    dl->AddRect(A, B, P.winBorder, U(6), 0, 1.f);
    DrawIcon(dl, ICON_FA_FILE_PEN, Pt(15, 14.5f), g->themeColors ? P.accent : P.text);
    TextL(dl, Pt(30, 0).x, Pt(0, 15).y, P.text, T("Log"));
    if (st.devMode)
    {
        char buf[48]; snprintf(buf, sizeof(buf), "%.0f FPS", ImGui::GetIO().Framerate);
        TextR(dl, Pt(345, 0).x, Pt(0, 15).y, P.title, buf, 15.f);
    }
    dl->AddLine(Pt(0, 27), Pt(360, 27), P.winBorder, 1.f);
    float fs = ImMax(10.f, g->size * 0.5f);
    float lh = U(fs + 4);
    int maxLines = (int)((size.y - U(36)) / lh);
    int start = ImMax(0, (int)gLog.size() - maxLines);
    dl->PushClipRect(Pt(0, 28), B, true);
    for (int i = start; i < (int)gLog.size(); i++)
        TextL(dl, Pt(12, 0).x, Pt(0, 36).y + lh * (i - start) + lh * 0.5f - U(4), P.text, gLog[i].c_str(), fs);
    dl->PopClipRect();
    for (int i = v0; i < dl->VtxBuffer.Size; i++) dl->VtxBuffer[i].col = WithA(dl->VtxBuffer[i].col, alpha);
    ImGui::Dummy(size);
    ImGui::End();
}

static void Island()
{
    if (!st.bindsIsland) return;
    std::vector<int> v;
    for (int i = 0; i < (int)gBinds.size(); i++) if (gBinds[i].visible && gBinds[i].key != ImGuiKey_None) v.push_back(i);
    float t = Anim(0x15A1A9D, v.empty() ? 0.f : 1.f, 10.f);
    if (t < 0.01f) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float rowh = U(22);
    float w = U(60);
    for (int i : v) w = ImMax(w, TextW(gBinds[i].label.c_str(), 14.f) + TextW(KeyName(gBinds[i].key), 14.f) + U(70));
    float h = U(14) + rowh * ImMax(1, (int)v.size());
    ImVec2 a(ds.x * 0.5f - w * 0.5f, U(10) - (1 - t) * U(20)), b(a.x + w, a.y + h);
    O = ImVec2(0, 0);
    int v0 = dl->VtxBuffer.Size;
    if (!st.disableShadows) for (int k = 0; k < 8; k++) dl->AddRectFilled(a - ImVec2(k, k - 3), b + ImVec2(k, k + 3), IM_COL32(0, 0, 0, 10), h * 0.5f + k);
    dl->AddRectFilled(a, b, IM_COL32(8, 8, 8, 240), ImMin(h * 0.5f, U(16)));
    dl->AddRect(a, b, P.popupBorder, ImMin(h * 0.5f, U(16)));
    for (int k = 0; k < (int)v.size(); k++)
    {
        Bind& bd = gBinds[v[k]];
        float cy = a.y + U(7) + rowh * (k + 0.5f);
        bool on = bd.target ? *bd.target : bd.value;
        dl->AddCircleFilled(ImVec2(a.x + U(16), cy), U(3.5f), on ? P.accent : P.iconOff);
        TextL(dl, a.x + U(28), cy, UmbrellaColor(200, 200, 200), bd.label.c_str(), 14.f);
        const char* kn = KeyName(bd.key);
        float kw = TextW(kn, 13.f) + U(10);
        ImVec2 ka(b.x - U(12) - kw, cy - U(8)), kb(b.x - U(12), cy + U(8));
        dl->AddRectFilled(ka, kb, UmbrellaColor(36, 39, 44), U(3));
        TextL(dl, ka.x + U(5), cy, UmbrellaColor(190, 190, 190), kn, 13.f);
    }
    for (int i = v0; i < dl->VtxBuffer.Size; i++) dl->VtxBuffer[i].col = WithA(dl->VtxBuffer[i].col, t);
}

static void Toasts()
{
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float y = ds.y - U(20);
    for (int i = (int)gToasts.size() - 1; i >= 0; i--)
    {
        Toast& t = gToasts[i];
        t.t += ImGui::GetIO().DeltaTime;
        float life = 3.2f;
        float a = ImSaturate(t.t / 0.2f) * ImSaturate((life - t.t) / 0.4f);
        float w = TextW(t.text.c_str(), 15.f) + U(52), h = U(36);
        ImVec2 pa(ds.x - U(20) - w + (1 - a) * U(30), y - h), pb(pa.x + w, y);
        int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled(pa, pb, P.popup, U(6));
        dl->AddRect(pa, pb, P.popupBorder, U(6));
        dl->AddRectFilled(ImVec2(pa.x, pa.y + U(8)), ImVec2(pa.x + U(2.5f), pb.y - U(8)), P.accent, U(1));
        Icon(dl, ICON_FA_BELL, 14.f, ImVec2(pa.x + U(20), (pa.y + pb.y) * 0.5f), P.accent);
        TextL(dl, pa.x + U(36), (pa.y + pb.y) * 0.5f, P.textBright, t.text.c_str(), 15.f);
        for (int k = v0; k < dl->VtxBuffer.Size; k++) dl->VtxBuffer[k].col = WithA(dl->VtxBuffer[k].col, a);
        y -= h + U(8);
        if (t.t > life) gToasts.erase(gToasts.begin() + i);
    }
}

static void Backdrop()
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ds, P.backdropTop, P.backdropTop, P.backdropBottom, P.backdropBottom);
    // soft warm glows (imitating a blurred game scene behind the menu)
    if (st.enableVisuals)
    {
        float tt = (float)ImGui::GetTime() * 0.15f;
        struct G { float x, y, r; ImU32 c; } gl[] = {
            { 0.25f, 0.30f, 0.45f, IM_COL32(90, 50, 30, 18) }, { 0.78f, 0.22f, 0.40f, IM_COL32(60, 40, 70, 16) },
            { 0.60f, 0.85f, 0.50f, IM_COL32(30, 50, 60, 16) },
        };
        for (auto& g : gl)
        {
            ImVec2 c(ds.x * (g.x + 0.03f * sinf(tt + g.y * 7)), ds.y * (g.y + 0.03f * cosf(tt + g.x * 5)));
            float r = ImMax(ds.x, ds.y) * g.r;
            for (int k = 0; k < 10; k++) dl->AddCircleFilled(c, r * (1.f - k * 0.09f), g.c, 64);
        }
    }
    // dim by blur factor
    dl->AddRectFilled(ImVec2(0, 0), ds, IM_COL32(0, 0, 0, (int)(client_gui::detail::menu_blur * 120)));
    if (!gVisible)
    {
        O = ImVec2(0, 0);
        std::string s = std::string(T("Press")) + " " + KeyName(st.menuKey) + " " + T("to open the menu");
        float w = TextW(s.c_str());
        TextL(dl, ds.x * 0.5f - w * 0.5f, ds.y * 0.5f, UmbrellaColor(150, 150, 150), s.c_str());
    }
}

// ---------------------------------------------------------------------------
// Input: key binds
// ---------------------------------------------------------------------------
static void ProcessKeys()
{
    ImGuiIO& io = ImGui::GetIO();
    if (gListenKey)
    {
        // verify pointer still valid (binds may be erased)
        bool valid = gListenKey == &st.menuKey || gListenKey == &st.reloadKey;
        for (auto& b : gBinds) if (&b.key == gListenKey) valid = true;
        if (!valid) { gListenKey = nullptr; return; }
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; k++)
        {
            if (k == ImGuiKey_MouseLeft || k == ImGuiKey_MouseRight || k == ImGuiKey_MouseWheelX || k == ImGuiKey_MouseWheelY) continue;
            if (k >= ImGuiKey_ReservedForModCtrl && k <= ImGuiKey_ReservedForModSuper) continue;
            if (ImGui::IsKeyPressed((ImGuiKey)k, false))
            {
                *gListenKey = (k == ImGuiKey_Escape) ? (int)ImGuiKey_None : k;
                gListenKey = nullptr;
                return;
            }
        }
        return;
    }
    if (io.WantTextInput) return;
    // Visibility is owned by the host Insert/bind handler.
    if (st.reloadKey != ImGuiKey_None && ImGui::IsKeyPressed((ImGuiKey)st.reloadKey, false)) {client_gui::detail::load_config();Notify("Config reloaded");}
    for (auto& b : gBinds)
    {
        if (b.key == ImGuiKey_None || !b.target) continue;
        switch (b.type)
        {
        case 0: if (ImGui::IsKeyPressed((ImGuiKey)b.key, false)) *b.target = !*b.target; break;
        case 1: *b.target = ImGui::IsKeyDown((ImGuiKey)b.key) ? b.value : !b.value; break;
        case 2: *b.target = b.value; break;
        }
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
void Menu::Init(int default_scale)
{
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    gSizedFonts.clear();
    for(int kind=0;kind<3;++kind){
      const float sizes[]={9,9.5f,10,11,12,13,14,15,16,18,18.6f,20,22};
      for(float size:sizes){
       if(kind==2&&(size==9.5f||size==18.6f))continue;
       const unsigned char* data=kind==0?font_lato:kind==1?font_lato_bold:font_fa;int length=int(kind==0?font_lato_size:kind==1?font_lato_bold_size:font_fa_size);
       const char* name=kind==0?"umbrella-lato":kind==1?"umbrella-lato-bold":"umbrella-fa";
       auto* face=weaver::ttf::addMemory(io,name,data,length,size*S);
       if(!face){ImFontConfig cfg;cfg.SizePixels=std::round(size*S);face=io.Fonts->AddFontDefault(&cfg);}
       gSizedFonts[{kind,int(std::lround(size*100))}]=face;
      }
    }
    FText=gSizedFonts[{0,1860}];FBold=gSizedFonts[{1,1860}];FIcon=gSizedFonts[{2,1500}];
    FLogo=weaver::ttf::addMemory(io,"umbrella-logo",astral_logo_data,sizeof(astral_logo_data),30*S);
    if(!FLogo)FLogo=FText;
    for (int i = 0; i < 5; i++) if (kScales[i] == default_scale) st.scaleIdx = i;
    stDefault = st;
    BuildPalette(st.theme, ImGui::ColorConvertFloat4ToU32(st.customAccent));
    ImGuiStyle& s = ImGui::GetStyle();
    ImGui::StyleColorsDark(&s);
    s.WindowRounding = 6; s.FrameRounding = 4; s.PopupRounding = 5; s.GrabRounding = 4;
    s.Colors[ImGuiCol_PopupBg] = ImVec4(0.086f, 0.086f, 0.086f, 1.f);
    s.Colors[ImGuiCol_Border] = ImVec4(0.15f, 0.15f, 0.15f, 1.f);
    Log("Umbrella menu initialised");
}

void Menu::Frame()
{
    S = MenuScale();FitWindows();

    gLang = st.lang;
    if(gDemo)ProcessKeys();
    if(gDemo)Backdrop();
    auto* backdrop=ImGui::GetBackgroundDrawList();
    client_gui::island_blur::background(backdrop,client_gui::detail::menu_blur*22.f);
    backdrop->AddRectFilled(ImVec2(0,0),ImGui::GetIO().DisplaySize,IM_COL32(0,0,0,int(client_gui::detail::menu_blur*50)));
    if (gVisible)
    {
        MenuWindow();
        if (gSettingsOpen) SettingsWindow();
    }
    if (st.logWindow) LogWindow();
    if(gDemo)Island();
    Toasts();
    gPosSet = false;
}

void Menu::ClearColor(float* rgb)
{
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(P.backdropBottom);
    rgb[0] = c.x; rgb[1] = c.y; rgb[2] = c.z;
}

void Menu::RequiredSize(int scale, float* w, float* h)
{
    float s = scale / 100.f;
    *w = (838 + 16 + 323 + 80) * s;
    *h = (727 + 80) * s;
}

void Menu::SetWindowPositions(float mx, float my, float sx, float sy)
{
    gMenuPos = ImVec2(mx, my); gSettingsPos = ImVec2(sx, sy); gPosSet = true;
}
void Menu::SetSettingsOpen(bool open) { gSettingsOpen = open; }
void Menu::DebugOpen(int what)
{
    if (what == 1) { st.theme = 2; BuildPalette(2, 0); }
}

namespace client_gui::umbrella {
void load_assets(ImGuiIO&,float dpi){gDpi=dpi;if(!gHostInitialized){st.scaleIdx=0;gPage=0;gSettingsOpen=true;gLayoutScale=0;gHostInitialized=true;}S=MenuScale();FitWindows();Menu::Init(kScales[st.scaleIdx]);gFontScale=S;gFontsDirty=false;}
bool fonts_dirty(){return gFontsDirty||std::abs(MenuScale()-gFontScale)>.01f;}
ImFont* hud_font(float pixels){return FText?weaver::ttf::at(FText,pixels):ImGui::GetFont();}
void debug_scale(int percent){for(int i=0;i<5;++i)if(kScales[i]==percent){st.scaleIdx=i;gFontsDirty=true;return;}}
float debug_visibility(){return gVisibility;}
ImU32 theme_accent(){return P.accent;}
int selected_theme(){return st.theme;}
ImVec4 custom_accent(){return st.customAccent;}
void set_theme(int index,ImVec4 custom){st.theme=std::clamp(index,0,6);st.customAccent=custom;BuildPalette(st.theme,ImGui::ColorConvertFloat4ToU32(custom));}
void draw(float dpi){
 auto& io=ImGui::GetIO();bool open=gDemo||client_gui::detail::menu_open.load();
 if(open!=gTransitionTarget){gTransitionTarget=open;gTransitionStart=gVisibility;gTransitionTime=0;}
 gTransitionTime+=std::min(io.DeltaTime,.05f);
 float t=ImClamp(gTransitionTime/(open?.180f:.140f),0.f,1.f);
 float ease=1.f-(1.f-t)*(1.f-t)*(1.f-t);
 gVisibility=ImLerp(gTransitionStart,open?1.f:0.f,ease);
 if(gVisibility<=.0001f)return;
 std::unordered_map<ImDrawList*,AnimationSlice> slices;
 auto remember=[&](ImDrawList* list){slices[list]={list->VtxBuffer.Size,list->CmdBuffer.Size};};
 for(auto* window:GImGui->Windows)if(window->LastFrameActive==GImGui->FrameCount)remember(window->DrawList);
 auto* background=ImGui::GetBackgroundDrawList();auto* foreground=ImGui::GetForegroundDrawList();remember(background);remember(foreground);
 ImVec2 mouse=io.MousePos;bool interactive=open&&t>=1.f;
 if(!interactive)io.MousePos=ImVec2(-FLT_MAX,-FLT_MAX);
 gDpi=dpi;gVisible=true;BeginBackend();ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha,1.f);ImGui::BeginDisabled(!interactive);ImGui::PushFont(PickFont(FText,15));Menu::Frame();ImGui::PopFont();ImGui::EndDisabled();ImGui::PopStyleVar();EndBackend();
 io.MousePos=mouse;
 float unit=MenuScale();
 ImVec2 lo=gMenuPos,hi=gMenuPos+ImVec2(838,559)*unit;
 if(gSettingsOpen){lo=ImMin(lo,gSettingsPos);hi=ImMax(hi,gSettingsPos+ImVec2(323,727)*unit);}
 ImVec2 pivot=(lo+hi)*.5f;float scale=.96f+.04f*gVisibility;
 for(auto* window:GImGui->Windows)AnimateDrawList(window->DrawList,slices[window->DrawList],pivot,scale,gVisibility,true);
 AnimateDrawList(background,slices[background],pivot,scale,gVisibility,false);
 AnimateDrawList(foreground,slices[foreground],pivot,scale,gVisibility,true);
}
void release(){gIslandColorsReady=false;gIslandEntries.clear();gIslandWidth=0;client_gui::island_blur::release();gVisibility=gTransitionStart=gTransitionTime=0;gTransitionTarget=false;gHostInitialized=false;gSizedFonts.clear();gEnabled.clear();gEnabledBefore.clear();gSettingProxies.clear();gListProxies.clear();gBinds.clear();gCtx={};gAnim.clear();gListenKey=nullptr;FText=FBold=FIcon=FLogo=nullptr;}
void demo(bool enabled){gDemo=enabled;gRail=enabled?3:2;gPage=enabled?2:0;}
void debug_select(const char* name){for(int rail=0;rail<7;++rail){gRail=rail;auto list=PageModules();for(size_t i=0;i<list.size();++i)if(std::string(list[i]->name())==name){gSelected[rail]=int(i);return;}}}
bool verify_fonts(){
 if(!FText||!FBold||!FIcon||!FText->FindGlyphNoFallback(0x0410)||!FIcon->FindGlyphNoFallback(0xf013))return false;
 for(auto* module:weaver::modules::all()){
  auto* icon=ModuleIcon(module);unsigned code=0;ImTextCharFromUtf8(&code,icon,nullptr);
  if(!FIcon->FindGlyphNoFallback(static_cast<ImWchar>(code)))return false;
 }
 return true;
}
ImVec4 debug_bounds(const char* name){if(std::string(name)=="settings:blur-slider")return gBlurSliderBounds;if(std::string(name)=="menu:main")return {gMenuPos.x,gMenuPos.y,gMenuPos.x+838*MenuScale(),gMenuPos.y+559*MenuScale()};if(std::string(name)=="menu:settings")return {gSettingsPos.x,gSettingsPos.y,gSettingsPos.x+323*MenuScale(),gSettingsPos.y+727*MenuScale()};auto it=gDebugBounds.find(name);return it==gDebugBounds.end()?ImVec4{}:it->second;}
ImVec2 draw_watermark(float dpi,const char* user,double ping,double bps,unsigned session_seconds,ImVec2& position){
 if(!gHostInitialized)return {};
 float oldScale=S;ImVec2 oldOrigin=O;S=dpi;O=ImVec2(0,0);
 const float scales[]={1.f,1.1f,1.2f,1.3f};S*=scales[std::clamp(client_gui::detail::hud_sizes[0],0,3)];
 constexpr float fontSize=18;auto* font=PickFont(FText,fontSize);
 auto measure=[&](const char* text){return font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text).x;};
 std::string nickname=user&&*user?user:"weaver";
 if(measure(nickname.c_str())>U(170)){
  std::string shortened;const char* at=nickname.c_str();
  while(*at){unsigned code=0;int count=ImTextCharFromUtf8(&code,at,nullptr);if(count<=0)break;
   auto next=shortened+std::string(at,count);if(measure((next+"…").c_str())>U(170))break;shortened=next;at+=count;
  }
  nickname=shortened+"…";
 }
 char latency[32]{};if(std::isfinite(ping)&&ping>=0&&ping<=5000)std::snprintf(latency,sizeof(latency),"%.0f MS",ping);else std::snprintf(latency,sizeof(latency),"-- MS");
 SYSTEMTIME now{};GetLocalTime(&now);char time[16]{};std::snprintf(time,sizeof(time),"%02u:%02u",now.wHour,now.wMinute);
 char fps[24]{};std::snprintf(fps,sizeof(fps),"%.0f FPS",ImGui::GetIO().Framerate);
 char speedText[32]{};if(std::isfinite(bps)&&bps>=0)std::snprintf(speedText,sizeof(speedText),"%.1f BPS",bps);else std::snprintf(speedText,sizeof(speedText),"-- BPS");
 char sessionText[32]{};std::snprintf(sessionText,sizeof(sessionText),"%02u:%02u:%02u",session_seconds/3600,(session_seconds/60)%60,session_seconds%60);
 float height=U(36),icon=U(18),innerGap=U(7),sectionGap=U(15);
 float width=U(12)+U(28)+sectionGap+icon+innerGap+measure(latency)+sectionGap+icon+innerGap+measure(nickname.c_str())+sectionGap+icon+innerGap+measure(time)+sectionGap+icon+innerGap+measure(fps)+sectionGap+icon+innerGap+measure(speedText)+sectionGap+icon+innerGap+measure(sessionText)+U(12);
 position=client_gui::responsive::clamp_position(position,ImVec2(width,height),ImGui::GetIO().DisplaySize);
 auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);ImVec2 lo=position,hi=lo+ImVec2(width,height);
 gDebugBounds["hud:watermark"]={lo.x,lo.y,hi.x,hi.y};
 const float rounding=U(14);
 for(int spread=12;spread>=1;--spread){
  float extent=U(float(spread));float weight=1.f-spread/13.f;
  ImVec2 offset(0,U(3));
  dl->AddRectFilled(lo+offset-ImVec2(extent,extent),hi+offset+ImVec2(extent,extent),IM_COL32(0,0,0,int(2+weight*7)),rounding+extent);
 }
 client_gui::island_blur::panel(dl,lo,hi,rounding,U(10));
 dl->AddRectFilled(lo,hi,IM_COL32(12,12,14,38),rounding);
 float cy=lo.y+height*.5f,x=lo.x+U(12);Logo(dl,ImVec2(x+U(14),cy),U(14),P.accent);x+=U(28)+sectionGap;
 ImU32 iconColor=P.accent,textColor=IM_COL32(220,220,227,255);
 float glyphTop=font->FindGlyph('H')->Y0,glyphBottom=font->FindGlyph('g')->Y1;
 float textY=std::round(cy-(glyphTop+glyphBottom)*.5f*U(fontSize)/font->FontSize);
 auto segment=[&](const char* glyph,const char* text){Icon(dl,glyph,18,ImVec2(std::round(x+icon*.5f),cy),iconColor);x+=icon+innerGap;dl->AddText(font,font->FontSize,ImVec2(std::round(x),textY),textColor,text);x+=measure(text)+sectionGap;};
 segment(ICON_FA_USER,nickname.c_str());segment(ICON_FA_CLOCK_ROTATE_LEFT,time);segment(ICON_FA_SIGNAL,latency);segment(ICON_FA_GAUGE_HIGH,fps);segment(ICON_FA_PERSON_RUNNING,speedText);segment(ICON_FA_STOPWATCH,sessionText);
 S=oldScale;O=oldOrigin;return ImVec2(width,height);
}
ImVec2 draw_binds_island(float dpi,bool editing,ImVec2& position){
 if(!gHostInitialized)return {};
 for(auto& entry:gIslandEntries)entry.present=false;
 auto setRow=[&](std::string name,std::string key,bool active){
  auto found=std::find_if(gIslandEntries.begin(),gIslandEntries.end(),[&](auto& row){return row.name==name;});
  if(found==gIslandEntries.end()){gIslandEntries.push_back({name,key});found=gIslandEntries.end()-1;}
  found->key=key;found->active=active;found->present=true;
 };
 bool any=false;
 for(auto* module:weaver::modules::all())if(module->key()&&(!client_gui::detail::keys_only_active||module->enabled())){
  setRow(module->name(),weaver::binds::keyName(module->key()),module->enabled());any=true;
 }
 if(!any&&editing){setRow("Binds","—",false);any=true;}
 float smoothing=1.f-expf(-16.f*std::min(ImGui::GetIO().DeltaTime,.05f));
 for(auto& row:gIslandEntries){
  row.visibility=ImLerp(row.visibility,row.present?1.f:0.f,smoothing);
  row.activation=ImLerp(row.activation,row.active&&row.present?1.f:0.f,smoothing);
  if(fabsf(row.visibility-(row.present?1.f:0.f))<.002f)row.visibility=row.present?1.f:0.f;
 }
 gIslandEntries.erase(std::remove_if(gIslandEntries.begin(),gIslandEntries.end(),[](auto& row){return !row.present&&row.visibility==0;}),gIslandEntries.end());
 float savedScale=S;ImVec2 savedOrigin=O;S=dpi;O=ImVec2(0,0);
 const float sizes[]={1.f,1.1f,1.2f,1.3f};S*=sizes[std::clamp(client_gui::detail::hud_sizes[1],0,3)];
 float t=Anim(0x41535452,any?1.f:0.f,12.f);
 if(t<.01f&&gIslandEntries.empty()){S=savedScale;O=savedOrigin;return {};}
 auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);float rowh=U(26),header=U(30),gap=U(5);
 const float textSize=18.f;auto* font=PickFont(FText,textSize);
 auto measure=[&](const std::string& text){return font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text.c_str()).x;};
 float keyColumn=U(32);
 for(auto& row:gIslandEntries)keyColumn=ImMax(keyColumn,measure(row.key)+U(8));
 float wantedWidth=ImMax(U(205),measure("Binds Island")+U(57)),height=header;
 for(auto& row:gIslandEntries){wantedWidth=ImMax(wantedWidth,measure(row.name)+keyColumn+U(36));height+=(rowh+gap)*row.visibility;}
 float glyphTop=0,glyphBottom=font->FontSize;
 if(auto* capital=font->FindGlyphNoFallback('H')){glyphTop=capital->Y0;glyphBottom=capital->Y1;}
 float glyphScale=1.f;
 auto inkBounds=[&](const std::string& text){
  float advance=0,left=FLT_MAX,right=-FLT_MAX;const char* at=text.c_str();const char* end=at+text.size();
  while(at<end){unsigned int codepoint=0;int count=ImTextCharFromUtf8(&codepoint,at,end);if(count<=0)break;at+=count;
   if(const auto* glyph=font->FindGlyph(static_cast<ImWchar>(codepoint))){
    left=ImMin(left,advance+glyph->X0*glyphScale);right=ImMax(right,advance+glyph->X1*glyphScale);advance+=glyph->AdvanceX*glyphScale;
   }
  }
  return left==FLT_MAX?ImVec2(0,0):ImVec2(left,right);
 };
 if(gIslandWidth<=0)gIslandWidth=wantedWidth;else gIslandWidth=ImLerp(gIslandWidth,wantedWidth,smoothing);
 float width=gIslandWidth;
 if(position.x<0||position.y<0)position=ImVec2((ImGui::GetIO().DisplaySize.x-width)*.5f/dpi,10);
 auto clamped=client_gui::responsive::clamp_position(position*dpi,ImVec2(width,height),ImGui::GetIO().DisplaySize);position=clamped/dpi;
 ImVec2 a=position*dpi+ImVec2(0,-(1-t)*U(20));
 int start=dl->VtxBuffer.Size;
 const ImU32 foreground=P.textBright;
 ImVec4 targetHeader=ImGui::ColorConvertU32ToFloat4(LerpC(P.win,P.accent,.09f));
 ImVec4 targetTitle=ImGui::ColorConvertU32ToFloat4(LerpC(P.textBright,P.accent,.18f));
 ImVec4 targetIcon=ImGui::ColorConvertU32ToFloat4(LerpC(P.textBright,P.accent,.60f));
 if(!gIslandColorsReady){gIslandHeaderColor=targetHeader;gIslandTitleColor=targetTitle;gIslandIconColor=targetIcon;gIslandColorsReady=true;}
 float colorStep=1.f-expf(-11.f*std::min(ImGui::GetIO().DeltaTime,.05f));
 gIslandHeaderColor=ImLerp(gIslandHeaderColor,targetHeader,colorStep);
 gIslandTitleColor=ImLerp(gIslandTitleColor,targetTitle,colorStep);
 gIslandIconColor=ImLerp(gIslandIconColor,targetIcon,colorStep);
 ImU32 headerText=ImGui::ColorConvertFloat4ToU32(gIslandTitleColor);
 ImU32 islandIcon=ImGui::ColorConvertFloat4ToU32(gIslandIconColor);
 dl->AddRectFilled(a,a+ImVec2(width,header),ImGui::ColorConvertFloat4ToU32(gIslandHeaderColor),U(6));
 // Resolution-independent capsules: a single antialiased contour per stroke.
 float iconScale=U(23)/64.f;ImVec2 iconOrigin=a+ImVec2(U(20)-U(11.5f),(header-39*iconScale)*.5f);
 auto capsule=[&](ImVec2 from,ImVec2 to,float radius){
  from=iconOrigin+from*iconScale;to=iconOrigin+to*iconScale;radius*=iconScale;
  float angle=atan2f(to.y-from.y,to.x-from.x);ImVec2 points[26];int count=0;
  for(int i=0;i<=12;++i){float t=angle-IM_PI*.5f+IM_PI*i/12;points[count++]=to+ImVec2(cosf(t),sinf(t))*radius;}
  for(int i=0;i<=12;++i){float t=angle+IM_PI*.5f+IM_PI*i/12;points[count++]=from+ImVec2(cosf(t),sinf(t))*radius;}
  dl->AddConvexPolyFilled(points,count,islandIcon);
 };
 capsule(ImVec2(32,3),ImVec2(32,15),3);
 capsule(ImVec2(11,12),ImVec2(18,20),3);
 capsule(ImVec2(46,20),ImVec2(53,12),3);
 capsule(ImVec2(3,36),ImVec2(10,36),3);
 capsule(ImVec2(22,36),ImVec2(42,36),3);
 capsule(ImVec2(54,36),ImVec2(61,36),3);
 dl->AddLine(a+ImVec2(U(36),U(5)),a+ImVec2(U(36),header-U(5)),WithA(headerText,.15f),U(1));
 TextL(dl,a.x+U(45),a.y+header*.5f,headerText,"Binds Island",textSize);
 float cursor=a.y+header;
 for(auto& row:gIslandEntries){if(row.visibility<.001f)continue;
  float visibleHeight=(rowh+gap)*row.visibility;
  float top=cursor+gap;cursor+=visibleHeight;
  dl->PushClipRect(ImVec2(a.x,cursor-visibleHeight),ImVec2(a.x+width,cursor),true);
  int first=dl->VtxBuffer.Size;
  float offset=U(10)*(1-row.visibility);
  ImVec2 lo(a.x+offset,top),hi(a.x+width,top+rowh);
  client_gui::island_blur::panel(dl,lo,hi,U(6),U(10));
  dl->AddRectFilled(lo,hi,IM_COL32(12,12,14,51),U(6));

  float cy=top+rowh*.5f;
  ImU32 color=LerpC(P.text,P.textBright,row.activation);
  float baselineY=std::round(cy-(glyphTop+glyphBottom)*glyphScale*.5f);
  float keyRight=hi.x-U(8),keyLeft=keyRight-keyColumn;
  ImVec2 nameInk=inkBounds(row.name),keyInk=inkBounds(row.key);
  dl->PushClipRect(ImVec2(lo.x,top),ImVec2(keyLeft-U(8),top+rowh),true);
  dl->AddText(font,font->FontSize,ImVec2(std::round(lo.x+U(8)-nameInk.x),baselineY),color,row.name.c_str());
  dl->PopClipRect();
  float keyX=std::round(keyRight-keyInk.y);
  dl->AddText(font,font->FontSize,ImVec2(keyX,baselineY),color,row.key.c_str());
  for(int i=first;i<dl->VtxBuffer.Size;++i)dl->VtxBuffer[i].col=WithA(dl->VtxBuffer[i].col,row.visibility);
  dl->PopClipRect();
 }
 for(int i=start;i<dl->VtxBuffer.Size;++i)dl->VtxBuffer[i].col=WithA(dl->VtxBuffer[i].col,t);
 S=savedScale;O=savedOrigin;return ImVec2(width,height);
}
ImVec2 hud_island(float dpi,int size,ImVec2 position,const char* title,HudIcon icon,const HudRow* rows,int count,bool draw){
 if(!gHostInitialized)return {};
 float savedScale=S;ImVec2 savedOrigin=O;
 const float sizes[]={1.f,1.1f,1.2f,1.3f};S=dpi*sizes[std::clamp(size,0,3)];O=ImVec2(0,0);
 auto* font=PickFont(FText,18.f);
 auto measure=[&](const char* text){return font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text?text:"").x;};
 float width=ImMax(U(205),measure(title)+U(57)),header=U(30),rowh=U(26),gap=U(5);
 for(int i=0;i<count;++i)width=ImMax(width,measure(rows[i].name)+measure(rows[i].value)+U(44));
 ImVec2 result(width,header+(rowh+gap)*count);
 if(draw){
  auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);position=ImVec2(std::round(position.x),std::round(position.y));
  ImU32 headerColor=gIslandColorsReady?ImGui::ColorConvertFloat4ToU32(gIslandHeaderColor):LerpC(P.win,P.accent,.09f);
  ImU32 titleColor=gIslandColorsReady?ImGui::ColorConvertFloat4ToU32(gIslandTitleColor):LerpC(P.textBright,P.accent,.18f);
  ImU32 iconColor=gIslandColorsReady?ImGui::ColorConvertFloat4ToU32(gIslandIconColor):LerpC(P.textBright,P.accent,.60f);
  dl->AddRectFilled(position,position+ImVec2(width,header),headerColor,U(6));
  const char* glyph=icon==HudIcon::Target?ICON_FA_USER:icon==HudIcon::Modules?ICON_FA_LIST_UL:ICON_FA_FLASK;
  Icon(dl,glyph,18,position+ImVec2(U(20),header*.5f),iconColor);
  dl->AddLine(position+ImVec2(U(36),U(5)),position+ImVec2(U(36),header-U(5)),WithA(titleColor,.15f),U(1));
  TextL(dl,position.x+U(45),position.y+header*.5f,titleColor,title,18.f);
  float glyphTop=0,glyphBottom=font->FontSize;
  if(auto* h=font->FindGlyphNoFallback('H')){glyphTop=h->Y0;glyphBottom=h->Y1;}
  auto ink=[&](const char* text){float advance=0,left=FLT_MAX,right=-FLT_MAX;const char* at=text?text:"";
   while(*at){unsigned cp=0;int n=ImTextCharFromUtf8(&cp,at,nullptr);if(n<=0)break;at+=n;if(auto* g=font->FindGlyph((ImWchar)cp)){left=ImMin(left,advance+g->X0);right=ImMax(right,advance+g->X1);advance+=g->AdvanceX;}}
   return left==FLT_MAX?ImVec2(0,0):ImVec2(left,right);};
  for(int i=0;i<count;++i){
   ImVec2 lo=position+ImVec2(0,header+gap+i*(rowh+gap)),hi=lo+ImVec2(width,rowh);
   client_gui::island_blur::panel(dl,lo,hi,U(6),U(10));dl->AddRectFilled(lo,hi,IM_COL32(12,12,14,51),U(6));
   float y=std::round(lo.y+rowh*.5f-(glyphTop+glyphBottom)*.5f);
   auto labelInk=ink(rows[i].name),valueInk=ink(rows[i].value);
   ImU32 color=LerpC(P.text,P.textBright,std::clamp(rows[i].active,0.f,1.f));
   float valueX=std::round(hi.x-U(8)-valueInk.y);
   dl->PushClipRect(lo,ImVec2(valueX-U(12),hi.y),true);
   dl->AddText(font,font->FontSize,{std::round(lo.x+U(8)-labelInk.x),y},color,rows[i].name);dl->PopClipRect();
   dl->AddText(font,font->FontSize,{valueX,y},color,rows[i].value);
  }
 }
 S=savedScale;O=savedOrigin;return result;
}
void tick(){client_gui::island_blur::begin_frame();if(!gHostInitialized)return;BeginBackend();ProcessKeys();EndBackend();}
}
