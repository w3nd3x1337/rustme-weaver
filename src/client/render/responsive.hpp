#pragma once
#include "imgui.h"
#include <algorithm>
#include <cmath>

namespace client_gui::responsive {
inline float scale_for(ImVec2 display,float dpi) {
    if(!std::isfinite(dpi)||dpi<=0)dpi=1;
    if(display.x<=0||display.y<=0)return std::clamp(dpi,.5f,2.f);
    float ratio=std::min(display.x/2560.f,display.y/1440.f);
    return std::round(std::clamp(ratio*dpi,.5f,2.f)*64.f)/64.f;
}
inline float margin(float scale){return std::max(4.f,std::round(24*scale));}
inline float menu_scale(ImVec2 display,float scale,float manual,bool settings) {
    float requested=scale*manual;
    if(display.x<=0||display.y<=0)return requested;
    float edge=margin(scale);
    float fit=std::min((display.x-2*edge)/(settings?1177.f:838.f),(display.y-2*edge)/(settings?727.f:559.f));
    return std::max(.1f,std::min(requested,fit));
}
inline ImVec2 clamp_position(ImVec2 position,ImVec2 size,ImVec2 display,float edge=0) {
    return {std::round(std::clamp(position.x,edge,std::max(edge,display.x-size.x-edge))),
            std::round(std::clamp(position.y,edge,std::max(edge,display.y-size.y-edge)))};
}
}
