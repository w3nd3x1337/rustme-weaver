#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cfloat>
#include <cstdio>
#include "client/ui/Menu/widgets.hpp"

namespace client_gui::detail {
void chevron(ImDrawList* draw, ImVec2 p, bool expanded, float scale, ImU32 color) {
    float direction = expanded ? -1.0f : 1.0f;
    draw->AddLine({p.x-5*scale,p.y-direction*2*scale}, {p.x,p.y+direction*2*scale}, color, 1.6f*scale);
    draw->AddLine({p.x,p.y+direction*2*scale}, {p.x+5*scale,p.y-direction*2*scale}, color, 1.6f*scale);
}

void icon(ImDrawList* draw,ImVec2 p,int kind,float scale) {
 const char* glyphs[]{u8"\uf6de",u8"\uf072",u8"\uf1b2",u8"\uf007",u8"\uf108",u8"\uf0ac",u8"\uf7b9"};
 if(!icons)return;
 const char* glyph=glyphs[std::clamp(kind,0,6)];
 ImVec2 size=icons->CalcTextSizeA(19*scale,FLT_MAX,0,glyph);
 draw->AddText(icons,19*scale,{p.x-size.x/2,p.y-size.y/2},ink,glyph);
}


}

namespace client_gui::widgets {
using namespace detail;
namespace {
constexpr ImU32 setting_ink = IM_COL32(82,91,107,255);
constexpr ImU32 option_ink = IM_COL32(148,157,173,255);
void hover_rect() {if(ImGui::IsItemHovered())ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),IM_COL32(0,0,0,14));}
void text(ImVec2 p,const char* label,float scale,ImU32 color=setting_ink) {
    ImGui::GetWindowDrawList()->AddText(bold,14*scale,p,color,label);
}
}

bool checkbox(const char* label,bool& value,float scale) {
    const float width=ImGui::GetContentRegionAvail().x;
    const float wrap=width-47*scale;
    ImVec2 size=bold->CalcTextSizeA(14*scale,FLT_MAX,wrap,label);
    const float height=std::max(27*scale,size.y+11*scale);
    ImVec2 pos=ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    bool pressed=ImGui::InvisibleButton("check",{width,height});
    hover_rect();
    if(pressed)value=!value;
    auto* draw=ImGui::GetWindowDrawList();
    draw->AddText(bold,14*scale,{pos.x+9*scale,pos.y+5*scale},setting_ink,label,nullptr,wrap);
    ImVec2 square{pos.x+width-27*scale,pos.y+(height-17*scale)/2};
    if(value) draw->AddRectFilled({square.x-scale,square.y-scale},{square.x+18*scale,square.y+18*scale},(blue & 0x00ffffffu) | (30u << 24),3*scale);
    draw->AddRectFilled(square,{square.x+17*scale,square.y+17*scale},value?blue:IM_COL32(207,215,225,255),2*scale);
    if(value) {
        draw->AddLine({square.x+4*scale,square.y+9*scale},{square.x+7*scale,square.y+12*scale},paper,2*scale);
        draw->AddLine({square.x+7*scale,square.y+12*scale},{square.x+13*scale,square.y+5*scale},paper,2*scale);
    }
    ImGui::PopID(); return pressed;
}

bool slider(const char* label,float& value,float minimum,float maximum,float scale,int decimals) {
    const float width=ImGui::GetContentRegionAvail().x;
    ImVec2 pos=ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    ImGui::InvisibleButton("slider",{width,46*scale});
    hover_rect();
    bool changed=false;
    if(ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        float fraction=std::clamp((ImGui::GetIO().MousePos.x-pos.x-9*scale)/(width-18*scale),0.0f,1.0f);
        float next=minimum+fraction*(maximum-minimum);
        float step=std::pow(10.0f,static_cast<float>(decimals));
        next=std::round(next*step)/step;
        changed=next!=value; value=next;
    }
    text({pos.x+9*scale,pos.y+3*scale},label,scale);
    auto* draw=ImGui::GetWindowDrawList();
    ImVec2 rail{pos.x+9*scale,pos.y+24*scale};
    float length=width-18*scale;
    draw->AddRectFilled(rail,{rail.x+length,rail.y+5*scale},IM_COL32(201,210,223,255),2*scale);
    float fraction=std::clamp((value-minimum)/(maximum-minimum),0.0f,1.0f);
    draw->AddRectFilled(rail,{rail.x+length*fraction,rail.y+5*scale},blue,2*scale);
    char start[24],end[24],current[24];
    std::snprintf(start,sizeof(start),"%.0f",minimum);
    std::snprintf(end,sizeof(end),"%.0f",maximum);
    std::snprintf(current,sizeof(current),decimals?"%.1f":"%.0f",value);
    text({pos.x+9*scale,pos.y+31*scale},start,scale);
    float current_width=bold->CalcTextSizeA(12*scale,FLT_MAX,0,current).x;
    float end_width=bold->CalcTextSizeA(12*scale,FLT_MAX,0,end).x;
    draw->AddText(bold,12*scale,{pos.x+(width-current_width)/2,pos.y+31*scale},setting_ink,current);
    draw->AddText(bold,12*scale,{pos.x+width-9*scale-end_width,pos.y+31*scale},option_ink,end);
    ImGui::PopID(); return changed;
}

bool choice(const char* label,int& selected,bool& expanded,std::initializer_list<const char*> options,float scale) {
    const float width=ImGui::GetContentRegionAvail().x;
    ImVec2 pos=ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    if(ImGui::InvisibleButton("choice",{width,27*scale}))expanded=!expanded;
    hover_rect();
    text({pos.x+9*scale,pos.y+5*scale},label,scale);
    chevron(ImGui::GetWindowDrawList(),{pos.x+width-17*scale,pos.y+13*scale},expanded,scale,setting_ink);
    bool changed=false;
    if(expanded) {
        int index=0;
        for(const char* option:options) {
            ImGui::PushID(index);
            ImVec2 item_pos=ImGui::GetCursorScreenPos();
            if(ImGui::InvisibleButton("option",{width,22*scale})) { changed=selected!=index;selected=index; }
            hover_rect();
            text({item_pos.x+24*scale,item_pos.y+3*scale},option,scale,index==selected?blue:option_ink);
            ImGui::PopID();++index;
        }
    }
    ImGui::PopID();return changed;
}

bool bind_row(const char* label,const char* value,float scale) {
    float width=ImGui::GetContentRegionAvail().x;
    ImVec2 pos=ImGui::GetCursorScreenPos();
    bool pressed=ImGui::InvisibleButton(label,{width,27*scale});
    hover_rect();
    text({pos.x+9*scale,pos.y+5*scale},label,scale);
    float text_width=bold->CalcTextSizeA(13*scale,FLT_MAX,0,value).x;
    ImGui::GetWindowDrawList()->AddText(bold,13*scale,{pos.x+width-10*scale-text_width,pos.y+6*scale},blue,value);
    return pressed;
}
}
