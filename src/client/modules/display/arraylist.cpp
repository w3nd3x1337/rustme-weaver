#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include <algorithm>
#include <cfloat>
#include "client/modules/display/hud.hpp"
#include "client/ui/hud/drag.hpp"
namespace client_gui::detail {
void render_overlay() {
 client_gui::display::draw();
 auto* draw=client_gui::draw_layer(client_gui::Layer::Hud);
 if(hud&&!watermark_on) {
  ImVec2 position=menu_open.load()?ImVec2{14,ImGui::GetIO().DisplaySize.y-28}:ImVec2{14,12};
  draw->AddText(bold,18,position,blue,"weaver");
 }
 if(!array_list)return;
 auto modules=active_modules();
 const float size=17,row=22;
 std::stable_sort(modules.begin(),modules.end(),[&](const auto& a,const auto& b){return bold->CalcTextSizeA(size,FLT_MAX,0,a.c_str()).x>bold->CalcTextSizeA(size,FLT_MAX,0,b.c_str()).x;});
 static ImVec2 position{-1,8};static lunaris::hud::HudDrag drag;float max_width=0;for(auto& name:modules)max_width=std::max(max_width,bold->CalcTextSizeA(size,FLT_MAX,0,name.c_str()).x+10);auto display=ImGui::GetIO().DisplaySize;if(position.x<0)position.x=display.x-10-max_width;position.x=std::clamp(position.x,0.f,std::max(0.f,display.x-max_width));position.y=std::clamp(position.y,0.f,std::max(0.f,display.y-row*modules.size()));bool chat=client_gui::display::chat_open()&&!menu_open.load();client_gui::display::register_drag_region(position,{position.x+max_width,position.y+row*modules.size()});drag.update(position,{position.x+max_width,position.y+row*modules.size()},chat,1,position);
 const float right=position.x+max_width;
 float y=position.y;
 for(const auto& name:modules) {
  float width=bold->CalcTextSizeA(size,FLT_MAX,0,name.c_str()).x+10;
  for(int spread=7;spread>0;--spread)draw->AddRectFilled({right-width-spread,y-spread},{right+spread,y+row+spread},(blue&0x00ffffffu)|(static_cast<unsigned>(3+(7-spread))*1u<<24),2);
  draw->AddRectFilled({right-width,y},{right,y+row},(blue&0x00ffffffu)|(225u<<24));
  draw->AddText(bold,size,{right-width+5,y+2},IM_COL32(0,0,0,65),name.c_str());
  draw->AddText(bold,size,{right-width+4,y+1},paper,name.c_str());
  y+=row;
 }
}
}
