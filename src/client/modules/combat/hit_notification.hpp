#pragma once
#include <windows.h>
#include "imgui.h"
#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/render/layers.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
namespace client_gui::hit_notification {
inline bool enabled=true;
inline float duration=2.2f,vertical=58;
inline ImFont* font=nullptr;
struct Notice {ULONGLONG started;bool head;};
inline std::vector<Notice> notices;
inline void push(bool head){if(!enabled)return;if(notices.size()>=4)notices.erase(notices.begin());notices.push_back({GetTickCount64(),head});}
inline void draw(){
 if(!enabled){notices.clear();return;}auto now=GetTickCount64();float life=std::isfinite(duration)?std::clamp(duration,1.f,5.f):2.2f;
 notices.erase(std::remove_if(notices.begin(),notices.end(),[&](const auto& n){return now-n.started>life*1000;}),notices.end());
 auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);auto display=ImGui::GetIO().DisplaySize;unsigned index=0;
 namespace u=client_gui::umbrella;float dpi=client_gui::detail::loaded_dpi;
 for(auto it=notices.rbegin();it!=notices.rend();++it){
  float age=(now-it->started)*.001f;float fade=std::clamp(age/.12f,0.f,1.f)*std::clamp((life-age)/.35f,0.f,1.f);
  u::HudRow row{"Попадание",it->head?"В голову":"В цель"};
  auto size=u::hud_island(dpi,0,{},"Hit confirmation",u::HudIcon::Target,&row,1,false);
  float left=std::max(0.f,std::floor((display.x-size.x)*.5f));
  float top=std::min(std::max(0.f,display.y-size.y),std::floor(display.y*std::clamp(vertical,20.f,85.f)*.01f+index++*(size.y+6*dpi)));
  int first=dl->VtxBuffer.Size;
  u::hud_island(dpi,0,{left,top},"Hit confirmation",u::HudIcon::Target,&row,1);
  for(int i=first;i<dl->VtxBuffer.Size;++i){auto& c=dl->VtxBuffer[i].col;unsigned a=(c>>IM_COL32_A_SHIFT)&255;c=(c&~(255u<<IM_COL32_A_SHIFT))|(unsigned(a*fade)<<IM_COL32_A_SHIFT);}
 }
}
}
