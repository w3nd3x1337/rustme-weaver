#include "client/ui/hud/skeet.hpp"
#include <cstring>
#include "client/render/layers.hpp"
#include "client/ui/hud/impl/keybinds.hpp"

#include "client/ui/hud/style.hpp"

#include "imgui.h"

#include <algorithm>
#include <cmath>

namespace weaver::hud::keybinds {
namespace {

namespace nl = style::nl;
using style::col;


constexpr const char* kEmpty = "нет привязок";
constexpr float kRowH = 20.0f;
constexpr float kRowGap = 3.0f;
constexpr float kSlide = 7.0f;

float nameWidth(const style::Metrics& m, const char* name) {
    return m.px(nl::kPad) * 2.0f + style::textWidth(m.body, name);
}

float keyWidth(const style::Metrics& m, const char* key) {
    return std::max(m.px(kRowH), m.px(nl::kPad) * 2.0f + style::textWidth(m.chip, key));
}

float rowWidth(const style::Metrics& m, const Row& r) {
    return nameWidth(m, r.name) + m.px(nl::kGap) + keyWidth(m, r.key);
}

float contentTop(const style::Metrics& m) { return m.px(nl::kBarH) + m.px(nl::kBarGap); }

float rowTone(int i, int count) { return count > 1 ? (float)i / (float)(count - 1) : 0.0f; }

}

Size legacyMeasure(const style::Metrics& m, const Row* rows, int count,const char* title) {
    float w = nl::barWidth(m, title);
    for (int i = 0; i < count; ++i) w = std::max(w, rowWidth(m, rows[i]));
    if (!count) w = std::max(w, nameWidth(m, kEmpty));

    const float rowH = m.px(kRowH);
    const float rowsH = count ? (float)count * rowH + (float)(count - 1) * m.px(kRowGap) : rowH;
    return { std::floor(w), std::floor(contentTop(m) + rowsH) };
}

void legacyDraw(float x, float y, const style::Metrics& m, const Row* rows, int count, float alpha,const char* title,style::Icon icon) {
    if (!(alpha > 0.004f)) return;
    alpha = std::min(alpha, 1.0f);

    const ImVec2 p0(std::floor(x), std::floor(y));

    ImDrawList* dl = client_gui::draw_layer(client_gui::Layer::Hud);
    nl::bar(dl, p0, nl::barWidth(m, title), title, icon, m, alpha);

    const float pad = m.px(nl::kPad);
    const float gap = m.px(nl::kGap);
    const float rowH = m.px(kRowH);
    float rowY = std::floor(p0.y + contentTop(m));

    if (!count) {
        const float w = nameWidth(m, kEmpty);
        nl::plate(dl, ImVec2(p0.x, rowY), ImVec2(p0.x + w, rowY + rowH), m, alpha);
        style::text(dl, m.body, p0.x + pad, style::baseline(m.body, rowY, rowH),
                    color::fade(col().dim, alpha * 0.9f), kEmpty);
        return;
    }

    for (int i = 0; i < count; ++i) {
        const Row& r = rows[i];
        const float show = std::clamp(r.appear, 0.0f, 1.0f);
        const float act = std::clamp(r.active, 0.0f, 1.0f);
        const float a = alpha * show;
        const float rowX = std::floor(p0.x - m.px(kSlide) * (1.0f - show));
        const float nw = nameWidth(m, r.name);
        const float kw = keyWidth(m, r.key);

        const ImVec2 n0(rowX, rowY), n1(rowX + nw, rowY + rowH);
        nl::plate(dl, n0, n1, m, a);
        style::text(dl, m.body, n0.x + pad, style::baseline(m.body, rowY, rowH),
                    color::fade(color::mix(col().dim, col().text, act), a), r.name);

        const ImVec2 k0(n1.x + gap, rowY), k1(k0.x + kw, rowY + rowH);
        nl::plate(dl, k0, k1, m, a);
        if (act > 0.004f) style::accentFill(dl, k0, k1, m.px(nl::kRounding), a * act);
        const float tw = style::textWidth(m.chip, r.key);
        style::text(dl, m.chip, k0.x + (kw - tw) * 0.5f, style::baseline(m.chip, rowY, rowH),
                    color::fade(color::mix(col().dim, col().onAccent, act), a), r.key);

        rowY += rowH + m.px(kRowGap);
    }
}

Size measure(const style::Metrics& m,const Row* rows,int count,const char* title){
 if(std::strcmp(title,"Binds"))return legacyMeasure(m,rows,count,title);
 float w=std::max(m.px(150),style::textWidth(skeet::font(m),"keybinds")+m.px(24));
 for(int i=0;i<count;++i)w=std::max(w,style::textWidth(skeet::font(m),rows[i].name)+style::textWidth(skeet::font(m),rows[i].key)+m.px(42));
 return {w,m.px(30)+std::max(1,count)*m.px(18)+m.px(7)};
}
void draw(float x,float y,const style::Metrics& m,const Row* rows,int count,float alpha,const char* title,style::Icon icon){
 if(std::strcmp(title,"Binds")){legacyDraw(x,y,m,rows,count,alpha,title,icon);return;}
 if(alpha<=.004f)return;
 auto size=measure(m,rows,count,title);x=std::floor(x);y=std::floor(y);
 auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);
 skeet::panel(dl,{x,y},{x+size.w,y+size.h},alpha);
 auto* f=skeet::font(m);float tw=style::textWidth(f,"keybinds");
 skeet::text(dl,m,x+(size.w-tw)*.5f,y+m.px(9),"keybinds",alpha);
 dl->AddLine({x+m.px(7),y+m.px(27)},{x+size.w-m.px(7),y+m.px(27)},skeet::color(50,50,50,255,alpha));
 if(!count)skeet::text(dl,m,x+m.px(12),y+m.px(32),"no binds",alpha,false);
 for(int i=0;i<count;++i){auto& row=rows[i];float a=alpha*std::clamp(row.appear,0.f,1.f),ry=y+m.px(32+i*18);
  skeet::text(dl,m,x+m.px(12),ry,row.name,a,row.active>.5f);
  skeet::text(dl,m,x+size.w-m.px(12)-style::textWidth(f,row.key),ry,row.key,a,row.active>.5f);
 }
}

}
