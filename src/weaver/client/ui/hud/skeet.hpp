#pragma once
#include "client/ui/hud/style.hpp"
#include <algorithm>
namespace weaver::hud::skeet {
inline ImFont* font(const style::Metrics& m){return style::fontOr(m.plain);}
inline ImU32 color(int r,int g,int b,int a,float alpha){return IM_COL32(r,g,b,int(a*std::clamp(alpha,0.f,1.f)));}
inline void panel(ImDrawList* dl,ImVec2 p,ImVec2 end,float alpha=1){
 auto c=[&](int r,int g,int b,int a){return color(r,g,b,a,alpha);};
 dl->AddRectFilled({p.x-1,p.y-1},{end.x+1,end.y+1},c(0,0,0,230));
 dl->AddRectFilled(p,end,c(18,18,18,245));
 dl->AddRect({p.x+1,p.y+1},{end.x-1,end.y-1},c(65,65,65,255));
 dl->AddRect({p.x+2,p.y+2},{end.x-2,end.y-2},c(8,8,8,255));
 float mid=(p.x+end.x)*.5f;
 dl->AddRectFilledMultiColor({p.x+3,p.y+3},{mid,p.y+4},c(95,175,210,255),c(170,105,190,255),c(170,105,190,255),c(95,175,210,255));
 dl->AddRectFilledMultiColor({mid,p.y+3},{end.x-3,p.y+4},c(170,105,190,255),c(180,205,95,255),c(180,205,95,255),c(170,105,190,255));
}
inline void text(ImDrawList* dl,const style::Metrics& m,float x,float y,const char* value,float alpha=1,bool active=true){
 auto* f=font(m);dl->AddText(f,f->FontSize,{x+1,y+1},color(0,0,0,255,alpha),value);
 dl->AddText(f,f->FontSize,{x,y},active?color(235,235,235,255,alpha):color(140,140,140,255,alpha),value);
}
}
