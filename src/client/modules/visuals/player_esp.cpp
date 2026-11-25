#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/widgets.hpp"
#include "client/render/ttf_font.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/combat/friends.hpp"
#include <cstdio>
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
ImFont* tag_font() {return esp_font?esp_font:regular;}
void name_tag(ImVec2 anchor,const std::string& name,bool friend_tag=false) {
 if(name.empty())return;
 ImFont* font=tag_font();if(!font)return;
 float scale=font->FontSize/14.f;
 ImVec2 size=font->CalcTextSizeA(font->FontSize,FLT_MAX,0,name.c_str());
 float px=4*scale,height=20*scale;
 ImVec2 lo{std::floor(anchor.x-size.x/2-px),std::floor(anchor.y-19*scale)};
 ImVec2 hi{lo.x+std::ceil(size.x+px*2),lo.y+height};
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 float alpha=std::clamp(esp_color[3],0.f,1.f);
 draw->AddRectFilled(lo,hi,IM_COL32(0,0,0,static_cast<int>(alpha*120)));
 float top=FLT_MAX,bottom=-FLT_MAX;
 for(const char* p=name.c_str();*p;){unsigned cp=0;int count=ImTextCharFromUtf8(&cp,p,nullptr);if(count<=0)break;p+=count;
  if(auto* glyph=font->FindGlyph(static_cast<ImWchar>(cp));glyph&&glyph->Visible){top=std::min(top,glyph->Y0);bottom=std::max(bottom,glyph->Y1);}}
 ImVec2 text{lo.x+px,top<=bottom?std::floor(lo.y+(height-(bottom-top))*.5f-top):lo.y+2*scale};
 ImU32 text_color=friend_tag?IM_COL32(125,225,155,static_cast<int>(alpha*255)):IM_COL32(245,245,245,static_cast<int>(alpha*255));
 draw->AddText(font,font->FontSize,text,text_color,name.c_str());
}

void item_badge(ImVec2 anchor,const std::string& item) {
 if(!esp_item_icon||item.empty())return;
 const auto* icon=client_gui::items::find(item);
 if(!icon){name_tag(anchor,client_gui::items::display_name(item));return;}
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 float size=std::round(esp_icon_size),alpha=std::clamp(esp_color[3],0.f,1.f);
 ImVec2 lo{std::round(anchor.x-size/2),std::round(anchor.y-size)},hi{lo.x+size,lo.y+size};
 float spread=std::max(1.f,std::round(size/26));
 for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy){
  if(!dx&&!dy)continue;
  draw->AddImage(static_cast<ImTextureID>(icon->atlas),{lo.x+dx*spread,lo.y+dy*spread},{hi.x+dx*spread,hi.y+dy*spread},{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(0,0,0,static_cast<int>(alpha*130)));
 }
 draw->AddImage(static_cast<ImTextureID>(icon->atlas),lo,hi,{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(255,255,255,static_cast<int>(alpha*255)));
}
}

bool draw_box(const std::array<double,16>& modelview,const std::array<double,16>& projection,const std::array<int,4>& viewport,double width,double height,double depth,const std::string& name,const std::string& item,int ammo,Health health) {
 bool badge=esp_item_icon&&!client_gui::items::display_name(item).empty();
 if(!esp_lines&&!esp_tags&&!badge)return false;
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
 ImU32 color=weaver::theme::p().accent.withAlpha(esp_color[3]).u32();
 ImU32 outline=IM_COL32(0,0,0,static_cast<int>(esp_color[3]*220));
 if(esp_lines) {
  if(box_style==1){
   if(esp_corners){
    float sx=(hi.x-lo.x)*.25f,sy=(hi.y-lo.y)*.25f;
    for(int pass=0;pass<2;++pass)for(int row=0;row<2;++row)for(int col=0;col<2;++col){
     ImVec2 corner{col?hi.x:lo.x,row?hi.y:lo.y};
     ImU32 tint=pass?color:outline;float thickness=pass?line_width:line_width+2;
     draw->AddLine(corner,{corner.x+(col?-sx:sx),corner.y},tint,thickness);
     draw->AddLine(corner,{corner.x,corner.y+(row?-sy:sy)},tint,thickness);
    }
   }else{draw->AddRect(lo,hi,outline,0,0,line_width+2);draw->AddRect(lo,hi,color,0,0,line_width);}
  }
  else for(const auto& segment:segments)draw->AddLine(segment.first,segment.second,color,line_width);
 }
 if(esp_tags&&!name.empty()){
  bool is_friend=client_gui::friends::contains(name);
  name_tag({(lo.x+hi.x)*.5f,lo.y},is_friend?name+" [F]":name,is_friend);
 }
 float below=hi.y+4;
 if(esp_tags){
  double distance=std::hypot(modelview[12],modelview[13],modelview[14]);
  if(std::isfinite(distance)){
   char label[48];std::snprintf(label,sizeof(label),"%.0fm",distance);
   float tag_scale=tag_font()?tag_font()->FontSize/14.f:1.f;
   name_tag({(lo.x+hi.x)*.5f,below+19*tag_scale},label);
   below+=20*tag_scale+4;
  }
 }
 if(badge){
  float tag_scale=tag_font()?tag_font()->FontSize/14.f:1.f;
  float above=lo.y-((esp_tags&&!name.empty())?20*tag_scale:0)-4;
  item_badge({(lo.x+hi.x)*.5f,above},item);
 }
 return esp_lines||(esp_tags&&!name.empty())||badge;
}
}
