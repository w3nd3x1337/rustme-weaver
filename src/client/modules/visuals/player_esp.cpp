#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/widgets.hpp"
#include "client/render/ttf_font.hpp"
#include "imgui_internal.h"
#include "util/color/themeUtil.hpp"
#include "util/color/colorUtil.hpp"
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace client_gui {
using namespace detail;
namespace {
struct Clip {double x{},y{},z{},w{};};
Clip multiply(const std::array<double,16>& m,Clip p) {
 return {m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12]*p.w,m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13]*p.w,m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14]*p.w,m[3]*p.x+m[7]*p.y+m[11]*p.z+m[15]*p.w};
}
float plane(const Clip& p,int i) {
 switch(i){case 0:return static_cast<float>(p.w+p.x);case 1:return static_cast<float>(p.w-p.x);case 2:return static_cast<float>(p.w+p.y);case 3:return static_cast<float>(p.w-p.y);case 4:return static_cast<float>(p.w+p.z);default:return static_cast<float>(p.w-p.z);}
}
bool clip_edge(Clip a,Clip b,Clip& start,Clip& finish) {
 double lower=0,upper=1;
 for(int i=0;i<6;++i){double p=plane(a,i),q=plane(b,i);if(p<0&&q<0)return false;if(p<0||q<0){double t=p/(p-q);if(p<0)lower=std::max(lower,t);else upper=std::min(upper,t);}}
 if(lower>upper)return false;
 auto at=[&](double t)->Clip{return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t};};
 start=at(lower);finish=at(upper);return start.w>1e-8&&finish.w>1e-8;
}
void name_tag(ImVec2 anchor,const std::string& name) {
 if(name.empty())return;
 ImFont* font=lunaris::ttf::at(regular,std::round(regular->FontSize*.9f));float scale=font->FontSize/15.0f;
 ImVec2 size=font->CalcTextSizeA(font->FontSize,FLT_MAX,0,name.c_str());
 float pad_x=std::round(4*scale),pad_y=std::round(2*scale);
 float width=std::ceil(size.x+pad_x*2),height=std::ceil(size.y+pad_y*2);
 float x=std::round(anchor.x)-std::floor(width/2),y=std::round(anchor.y-height/2);
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 lunaris::clickgui::ui::glow(draw,{x,y+std::round(2*scale)},{x+width,y+height+std::round(3*scale)},0,8*scale,lunaris::clickgui::ui::col().shadow.fade(.35f));
 draw->AddRectFilled({x,y},{x+width,y+height},lunaris::color::esp::kBg);
 float top=FLT_MAX,bottom=-FLT_MAX;
 for(const char* p=name.c_str();*p;){unsigned cp=0;int bytes=ImTextCharFromUtf8(&cp,p,nullptr);if(bytes<=0)break;p+=bytes;if(auto* glyph=font->FindGlyph(static_cast<ImWchar>(cp));glyph&&glyph->Visible){top=std::min(top,glyph->Y0);bottom=std::max(bottom,glyph->Y1);}}
 float text_y=top<=bottom?std::round(y+(height-(bottom-top))/2-top):y+pad_y;
 draw->AddText(font,font->FontSize,{std::floor(x+pad_x),text_y},lunaris::color::esp::kNick,name.c_str());
}
}

bool draw_box(const std::array<double,16>& modelview,const std::array<double,16>& projection,const std::array<int,4>& viewport,double width,double height,double depth,const std::string& name) {
 if(!esp_lines&&!esp_tags)return false;
 double x=width/2,z=depth/2;
 std::array<Clip,8> points{Clip{-x,0,-z,1},Clip{x,0,-z,1},Clip{x,0,z,1},Clip{-x,0,z,1},Clip{-x,height,-z,1},Clip{x,height,-z,1},Clip{x,height,z,1},Clip{-x,height,z,1}};
 for(auto& p:points)p=multiply(projection,multiply(modelview,p));
 constexpr unsigned edges[][2]{{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
 ImVec2 display=ImGui::GetIO().DisplaySize,scale=ImGui::GetIO().DisplayFramebufferScale;
 double buffer_width=display.x*scale.x,buffer_height=display.y*scale.y;
 if(buffer_width<=0||buffer_height<=0||viewport[2]<=0||viewport[3]<=0)return false;
 auto screen=[&](Clip p)->ImVec2{return {static_cast<float>((viewport[0]+(p.x/p.w+1)*viewport[2]/2)*display.x/buffer_width),static_cast<float>((buffer_height-viewport[1]-(p.y/p.w+1)*viewport[3]/2)*display.y/buffer_height)};};
 std::vector<std::pair<ImVec2,ImVec2>> segments;
 ImVec2 lo{FLT_MAX,FLT_MAX},hi{-FLT_MAX,-FLT_MAX};
 for(const auto& edge:edges){Clip a,b;if(!clip_edge(points[edge[0]],points[edge[1]],a,b))continue;ImVec2 first=screen(a),last=screen(b);if(!std::isfinite(first.x)||!std::isfinite(first.y)||!std::isfinite(last.x)||!std::isfinite(last.y))continue;segments.push_back({first,last});for(ImVec2 point:{first,last}){lo.x=std::min(lo.x,point.x);lo.y=std::min(lo.y,point.y);hi.x=std::max(hi.x,point.x);hi.y=std::max(hi.y,point.y);}}
 if(segments.empty())return false;
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 ImU32 color=lunaris::theme::p().accent.withAlpha(esp_color[3]).u32();
 ImU32 outline=IM_COL32(0,0,0,static_cast<int>(esp_color[3]*220));
 if(esp_lines) {
  if(box_style==1){draw->AddRect(lo,hi,outline,0,0,line_width+2);draw->AddRect(lo,hi,color,0,0,line_width);}
  else for(const auto& segment:segments)draw->AddLine(segment.first,segment.second,color,line_width);
 }
 if(esp_tags&&!name.empty()){
  Clip head=multiply(projection,multiply(modelview,{0,height+.35,0,1}));
  bool inside=head.w>1e-8;for(int i=0;i<6&&inside;++i)inside=plane(head,i)>=0;
  if(inside)name_tag(screen(head),name);
 }
 return esp_lines||(esp_tags&&!name.empty());
}
}
