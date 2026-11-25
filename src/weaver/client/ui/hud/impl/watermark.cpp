#include "client/render/layers.hpp"
#include "client/ui/hud/impl/watermark.hpp"
#include "client/ui/hud/drag.hpp"
#include "client/ui/hud/skeet.hpp"
#include <string>
#include <cstdio>
#include <cmath>
namespace weaver::hud::watermark {
void draw(float dpi,const style::Metrics& m,const Data& d,bool canDrag,ImVec2& posPx,HudDrag& drag,ImVec2* bounds){
 if(!(dpi>=.5f&&dpi<=4))dpi=1;
 std::string line="weaver";
 if(d.showUser&&d.user&&d.user[0])line+=" | "+std::string(d.user);
 if(d.showFps)line+=" | "+std::to_string(std::clamp(d.fps,0,9999))+" fps";
 if(d.showTime){int s=std::max(0,d.seconds);char time[32];snprintf(time,sizeof(time)," | %02d:%02d:%02d",s/3600,(s/60)%60,s%60);line+=time;}
 if(d.showServer&&d.server&&d.server[0])line+=" | "+std::string(d.server);
 float w=style::textWidth(skeet::font(m),line.c_str())+m.px(24),h=skeet::font(m)->FontSize+m.px(16);
 ImVec2 p{std::floor(posPx.x*dpi),std::floor(posPx.y*dpi)},end{p.x+w,p.y+h};
 auto* dl=client_gui::draw_layer(client_gui::Layer::Hud);skeet::panel(dl,p,end);
 skeet::text(dl,m,p.x+m.px(12),p.y+m.px(9),line.c_str());
 if(bounds)*bounds={w,h};
 drag.update(p,end,canDrag,dpi,posPx);
}
}
