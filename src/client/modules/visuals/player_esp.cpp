#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/widgets.hpp"
#include "client/render/ttf_font.hpp"
#include "client/modules/visuals/item_icons.hpp"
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

// Иконка предмета в руках и патроны в магазине. Иконка берётся из ресурсов игры
// по имени element_name, патроны — из NBT того же стака.
void item_badge(ImVec2 anchor,const std::string& item,int ammo) {
 if(item.empty())return;
 const client_gui::items::Icon* icon=esp_item_icon?client_gui::items::find(item):nullptr;
 bool show_ammo=esp_item_ammo&&ammo>=0;
 bool show_name=esp_item_icon&&!icon;
 if(!icon&&!show_ammo&&!show_name)return;
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 float size=std::round(esp_icon_size);
 float alpha=std::clamp(esp_color[3],0.0f,1.0f);
 float x=std::round(anchor.x),y=std::round(anchor.y);
 if(icon) {
  ImVec2 lo{x-size/2,y-size},hi{x+size/2,y};
  // Тёмный силуэт под иконкой: без подложки она теряется на светлом фоне,
  // а контур читается на любом.
  float spread=std::max(1.0f,std::round(size/26));
  ImU32 shade=IM_COL32(0,0,0,static_cast<int>(alpha*130));
  for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy) {
   if(!dx&&!dy)continue;
   draw->AddImage(static_cast<ImTextureID>(icon->atlas),{lo.x+dx*spread,lo.y+dy*spread},{hi.x+dx*spread,hi.y+dy*spread},{icon->u0,icon->v0},{icon->u1,icon->v1},shade);
  }
  draw->AddImage(static_cast<ImTextureID>(icon->atlas),lo,hi,{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(255,255,255,static_cast<int>(alpha*255)));
  y-=size+3;
 }
 if(!show_ammo&&!show_name)return;
 std::string label=show_name?item:std::string{};
 if(show_ammo){if(!label.empty())label+=" ";label+=std::to_string(ammo);}
 const char* text=label.c_str();
 ImFont* font=lunaris::ttf::at(regular,std::round(regular->FontSize*.8f));
 ImVec2 extent=font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text);
 float pad=std::round(3*font->FontSize/15.0f);
 float width=std::ceil(extent.x+pad*2),height=std::ceil(extent.y+pad);
 float left=x-std::floor(width/2),top=y-height;
 draw->AddRectFilled({left,top},{left+width,top+height},lunaris::color::esp::kBg);
 draw->AddText(font,font->FontSize,{std::floor(left+pad),std::floor(top+pad/2)},lunaris::theme::p().accent.withAlpha(alpha).u32(),text);
}
}

bool draw_box(const std::array<double,16>& modelview,const std::array<double,16>& projection,const std::array<int,4>& viewport,double width,double height,double depth,const std::string& name,const std::string& item,int ammo) {
 bool badge=(esp_item_icon||esp_item_ammo)&&!item.empty();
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
 ImU32 color=lunaris::theme::p().accent.withAlpha(esp_color[3]).u32();
 ImU32 outline=IM_COL32(0,0,0,static_cast<int>(esp_color[3]*220));
 if(esp_lines) {
  if(box_style==1){draw->AddRect(lo,hi,outline,0,0,line_width+2);draw->AddRect(lo,hi,color,0,0,line_width);}
  else for(const auto& segment:segments)draw->AddLine(segment.first,segment.second,color,line_width);
 }
 if((esp_tags&&!name.empty())||badge){
  Clip head=multiply(projection,multiply(modelview,{0,height+.35,0,1}));
  bool inside=head.w>1e-8;for(int i=0;i<6&&inside;++i)inside=plane(head,i)>=0;
  if(inside){
   ImVec2 point=screen(head);
   if(esp_tags&&!name.empty())name_tag(point,name);
   if(badge){
    ImFont* font=lunaris::ttf::at(regular,std::round(regular->FontSize*.9f));
    float tag_height=esp_tags&&!name.empty()?std::ceil(font->CalcTextSizeA(font->FontSize,FLT_MAX,0,name.c_str()).y+std::round(2*font->FontSize/15.0f)*2):0;
    item_badge({point.x,point.y-tag_height/2-2},item,ammo);
   }
  }
 }
 return esp_lines||(esp_tags&&!name.empty())||badge;
}
}
