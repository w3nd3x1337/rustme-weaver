#include "client/modules/display/hud.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/render/responsive.hpp"
#include "client/ui/hud/style.hpp"
#include "client/ui/hud/drag.hpp"
#include "client/ui/hud/impl/watermark.hpp"
#include "client/ui/hud/impl/keybinds.hpp"
#include "client/ui/hud/impl/targethud.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include <algorithm>
#include "backends/imgui_impl_win32.h"
#include <cstdio>
#include <atomic>
#include <mutex>
#include <cmath>
#include <istream>
#include <ostream>
namespace client_gui::display {
namespace {std::atomic<bool> chat_flag{false},dragging{false};std::mutex region_mutex;std::vector<std::pair<ImVec2,ImVec2>> regions;Data current;ImVec2 wm_pos{10,10},keys_pos{-1,-1},status_pos{10,130},target_pos{600,420};weaver::hud::HudDrag wm_drag,keys_drag,status_drag,target_drag,array_drag;ImVec2 array_pos{-1,8};ULONGLONG started=GetTickCount64();}
namespace {
struct SpeedTracker {
 std::uint64_t world=0,tick=0,window=0;double x=0,z=0,distance=0,bps=-1;
 void update(const Data& value){
  if(!value.position_valid){*this={};return;}
  if(world!=value.position_world||!tick||value.position_tick<tick||value.position_tick-tick>1000){world=value.position_world;tick=window=value.position_tick;x=value.position_x;z=value.position_z;distance=0;bps=-1;return;}
  if(value.position_tick==tick)return;
  double dt=(value.position_tick-tick)*.001,step=std::hypot(value.position_x-x,value.position_z-z);
  if(!std::isfinite(step)||step>8||step/dt>100){tick=window=value.position_tick;x=value.position_x;z=value.position_z;distance=0;bps=-1;return;}
  tick=value.position_tick;x=value.position_x;z=value.position_z;distance+=step;
  if(tick-window>=200){bps=distance/((tick-window)*.001);distance=0;window=tick;}
 }
} speed;
}
std::vector<Metric> active_status(const Status& s,float cold,float hot){std::vector<Metric> rows;if(!s.valid)return rows;auto add=[&](const char* name,int value,const char* unit){rows.push_back({name,std::to_string(value)+unit});};if(s.radiation>0)add("Радиация",s.radiation,"");if(s.comfort>0)add("Комфорт",s.comfort,"%");if(s.humidity>0)add("Влажность",s.humidity,"%");if(s.bleeding>0)add("Кровотечение",s.bleeding,"");if(s.temperature<cold)add("Холод",s.temperature,"°C");if(s.temperature>hot)add("Жара",s.temperature,"°C");return rows;}
void set_data(Data value){speed.update(value);chat_flag.store(value.chat_open);current=std::move(value);}
void set_chat_open(bool open){current.chat_open=open;chat_flag.store(open);}
void set_scene_data(const Data& value){speed.update(value);current.user=value.user;current.status=value.status;current.ping_ms=value.ping_ms;set_chat_open(value.chat_open);}
bool chat_open(){return chat_flag.load();}
bool captures_mouse(float x,float y,bool down){if(!chat_open())return false;if(!down)return dragging.exchange(false);std::lock_guard<std::mutex> lock(region_mutex);for(auto& r:regions)if(x>=r.first.x&&x<r.second.x&&y>=r.first.y&&y<r.second.y){dragging.store(true);return true;}return false;}
void save_positions(std::ostream& out){for(auto position:{wm_pos,keys_pos,status_pos,target_pos})out<<position.x<<' '<<position.y<<' ';}
bool load_positions(std::istream& in){
 ImVec2 values[4];for(auto& position:values)if(!(in>>position.x>>position.y)||!std::isfinite(position.x)||!std::isfinite(position.y)||position.x< -1||position.y< -1||position.x>32768||position.y>32768)return false;
 wm_pos=values[0];keys_pos=values[1];status_pos=values[2];target_pos=values[3];
 wm_drag={};keys_drag={};status_drag={};target_drag={};return true;
}
void save_array_position(std::ostream& out){out<<array_pos.x<<' '<<array_pos.y;}
bool load_array_position(std::istream& in){ImVec2 p;if(!(in>>p.x>>p.y)||!std::isfinite(p.x)||!std::isfinite(p.y)||p.x< -1||p.y< -1||p.x>32768||p.y>32768)return false;array_pos=p;array_drag={};return true;}
void draw(){
 using namespace detail;namespace h=weaver::hud;namespace u=client_gui::umbrella;
 auto& io=ImGui::GetIO();float dpi=loaded_dpi;bool menu=current.chat_open||menu_open.load();
 const ImVec2 before[]={wm_pos,keys_pos,status_pos,target_pos,array_pos};
 {std::lock_guard<std::mutex> lock(region_mutex);regions.clear();}
 if(!menu)dragging.store(false);
 auto region=[&](ImVec2 a,ImVec2 b){if(menu){std::lock_guard<std::mutex> lock(region_mutex);regions.push_back({a,b});}};
 if(watermark_on){ImVec2 pos{wm_pos.x*dpi,wm_pos.y*dpi};auto bounds=u::draw_watermark(dpi,current.user.c_str(),current.ping_ms,speed.bps,unsigned((GetTickCount64()-started)/1000),pos);region(pos,{pos.x+bounds.x,pos.y+bounds.y});wm_pos=ImVec2(pos.x/dpi,pos.y/dpi);wm_drag.update(pos,{pos.x+bounds.x,pos.y+bounds.y},menu,dpi,wm_pos);}
 if(keybinds_on){auto size=u::draw_binds_island(dpi,menu,keys_pos);if(size.x>0&&size.y>0){ImVec2 pos{keys_pos.x*dpi,keys_pos.y*dpi};region(pos,{pos.x+size.x,pos.y+size.y});keys_drag.update(pos,{pos.x+size.x,pos.y+size.y},menu,dpi,keys_pos);}}
 auto island=[&](ImVec2& position,h::HudDrag& drag,int size,const char* title,u::HudIcon icon,const std::vector<u::HudRow>& rows){
  ImVec2 bounds=u::hud_island(dpi,size,{},title,icon,rows.data(),(int)rows.size(),false);
  if(bounds.x<=0||bounds.y<=0)return;
  if(position.x<0)position.x=std::max(0.f,(io.DisplaySize.x-bounds.x)/dpi-10);
  auto fitted=responsive::clamp_position({position.x*dpi,position.y*dpi},bounds,io.DisplaySize);position={fitted.x/dpi,fitted.y/dpi};
  drag.update(fitted,{fitted.x+bounds.x,fitted.y+bounds.y},menu,dpi,position);
  ImVec2 pos{position.x*dpi,position.y*dpi};u::hud_island(dpi,size,pos,title,icon,rows.data(),(int)rows.size());
  region(pos,{pos.x+bounds.x,pos.y+bounds.y});
 };
 if(status_on){
  auto metrics=active_status(current.status,status_cold,status_hot);
  if(metrics.empty()&&menu)metrics={{"Радиация","7"},{"Комфорт","42%"}};
  if(!metrics.empty()){std::vector<u::HudRow> rows;for(auto& metric:metrics)rows.push_back({metric.name.c_str(),metric.value.c_str()});island(status_pos,status_drag,hud_sizes[2],"Status",u::HudIcon::Status,rows);}
 }
 if(targethud_on&&(!current.target.name.empty()||menu)){
  std::string name=current.target.name.empty()?"Превью цели":current.target.name;char distance[32]{};
  if(current.target.name.empty())std::snprintf(distance,sizeof(distance),"12.0 m");else std::snprintf(distance,sizeof(distance),"%.1f m",current.target.distance);
  std::vector<u::HudRow> rows{{"Игрок",name.c_str()},{"Дистанция",distance}};
  island(target_pos,target_drag,hud_sizes[3],"TargetHUD",u::HudIcon::Target,rows);
 }
 if(array_list){
  auto modules=active_modules();std::stable_sort(modules.begin(),modules.end(),[](const auto& a,const auto& b){return a.size()>b.size();});
  if(modules.empty()&&menu)modules={"PlayerESP","ArrayList"};
  if(!modules.empty()){std::vector<u::HudRow> rows;for(auto& name:modules)rows.push_back({name.c_str(),""});island(array_pos,array_drag,hud_sizes[1],"ArrayList",u::HudIcon::Modules,rows);}
 }
 const ImVec2 after[]={wm_pos,keys_pos,status_pos,target_pos,array_pos};static bool layout_dirty=false;
 for(int i=0;i<5;++i)if(before[i].x!=after[i].x||before[i].y!=after[i].y)layout_dirty=true;
 if(layout_dirty&&!ImGui::IsMouseDown(ImGuiMouseButton_Left)){save_config();layout_dirty=false;}
}
}
