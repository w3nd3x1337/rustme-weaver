#pragma once
#include "client/render/layers.hpp"
#include "util/color/themeUtil.hpp"
#include <algorithm>
#include <cmath>
namespace client_gui::crosshair {
inline bool enabled=true;
inline float length=190,gap=15,speed=12,opacity=1,red=255,green=255,blue=255;
inline int color_mode=2;
inline float alpha=0;
inline void reset(){alpha=0;}
inline void draw(bool aiming,bool available){
 if(!enabled||!available){reset();return;}
 auto& io=ImGui::GetIO();
 float step=speed<=3?1.f:std::clamp(io.DeltaTime,0.f,.1f)*speed;
 alpha=std::clamp(alpha+(aiming?step:-step),0.f,1.f);
 if(alpha<=0||io.DisplaySize.y<=0)return;
 float scale=io.DisplaySize.y/1080.f;
 float inner=std::clamp(gap,0.f,500.f)*scale;
 float outer=inner+std::clamp(length,1.f,500.f)*scale;
 float x=std::floor(io.DisplaySize.x*.5f),y=std::floor(io.DisplaySize.y*.5f);
 ImVec4 tint=color_mode==0?ImGui::ColorConvertU32ToFloat4(weaver::theme::p().accent.u32()):
  color_mode==1?ImVec4{1,1,1,1}:color_mode==2?ImVec4{0,0,0,1}:ImVec4{red/255.f,green/255.f,blue/255.f,1};
 tint.w=alpha*std::clamp(opacity,0.f,1.f);ImU32 solid=ImGui::ColorConvertFloat4ToU32(tint);
 tint.w=0;ImU32 clear=ImGui::ColorConvertFloat4ToU32(tint);
 auto* draw=client_gui::draw_layer(client_gui::Layer::Fov);
 draw->AddRectFilledMultiColor({x-outer,y},{x-inner,y+1},clear,solid,solid,clear);
 draw->AddRectFilledMultiColor({x+inner,y},{x+outer,y+1},solid,clear,clear,solid);
 draw->AddRectFilledMultiColor({x,y-outer},{x+1,y-inner},clear,clear,solid,solid);
 draw->AddRectFilledMultiColor({x,y+inner},{x+1,y+outer},solid,solid,clear,clear);
}
}
