#include "client/modules/display/hud.hpp"
#include "client/ui/Menu/guiState.hpp"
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
namespace client_gui::display {
namespace {std::atomic<bool> chat_flag{false},dragging{false};std::mutex region_mutex;std::vector<std::pair<ImVec2,ImVec2>> regions;Data current;ImVec2 wm_pos{10,10},keys_pos{10,232},status_pos{10,130},target_pos{600,420};lunaris::hud::HudDrag wm_drag,keys_drag,status_drag,target_drag;ULONGLONG started=GetTickCount64();}
std::vector<Metric> active_status(const Status& s,float cold,float hot){std::vector<Metric> rows;if(!s.valid)return rows;auto add=[&](const char* name,int value,const char* unit){rows.push_back({name,std::to_string(value)+unit});};if(s.radiation>0)add("Радиация",s.radiation,"");if(s.comfort>0)add("Комфорт",s.comfort,"%");if(s.humidity>0)add("Влажность",s.humidity,"%");if(s.bleeding>0)add("Кровотечение",s.bleeding,"");if(s.temperature<cold)add("Холод",s.temperature,"°C");if(s.temperature>hot)add("Жара",s.temperature,"°C");return rows;}
void set_data(Data value){chat_flag.store(value.chat_open);current=std::move(value);}
void set_chat_open(bool open){current.chat_open=open;chat_flag.store(open);}
void set_scene_data(const Data& value){current.user=value.user;current.status=value.status;set_chat_open(value.chat_open);}
bool chat_open(){return chat_flag.load();}
void register_drag_region(ImVec2 a,ImVec2 b){if(!chat_open()||client_gui::detail::menu_open.load())return;std::lock_guard<std::mutex> lock(region_mutex);regions.push_back({a,b});}
bool captures_mouse(float x,float y,bool down){if(!chat_open())return false;if(!down)return dragging.exchange(false);std::lock_guard<std::mutex> lock(region_mutex);for(auto& r:regions)if(x>=r.first.x&&x<r.second.x&&y>=r.first.y&&y<r.second.y){dragging.store(true);return true;}return false;}
void draw(){using namespace detail;namespace h=lunaris::hud;auto& io=ImGui::GetIO();float dpi=ImGui_ImplWin32_GetDpiScaleForHwnd(game_window);bool menu=current.chat_open&&!menu_open.load();{std::lock_guard<std::mutex> lock(region_mutex);regions.clear();}if(!menu)dragging.store(false);auto region=[&](ImVec2 a,ImVec2 b){if(menu){std::lock_guard<std::mutex> lock(region_mutex);regions.push_back({a,b});}};
 if(watermark_on){auto& m=h::style::metrics(static_cast<h::style::Size>(hud_sizes[0]));h::watermark::Data d;d.user=current.user.empty()?"weaver":current.user.c_str();d.fps=(int)io.Framerate;d.seconds=(int)((GetTickCount64()-started)/1000);d.showServer=false;h::watermark::draw(dpi,m,d,menu,wm_pos,wm_drag);region({wm_pos.x*dpi,wm_pos.y*dpi},{wm_pos.x*dpi+m.px(250),wm_pos.y*dpi+m.px(55)});}
 if(keybinds_on){auto& m=h::style::metrics(static_cast<h::style::Size>(hud_sizes[1]));std::vector<std::string> names,keys;std::vector<bool> active;for(auto* mod:lunaris::modules::all())if(mod->key()&&(!keys_only_active||mod->enabled())){names.emplace_back(mod->name());keys.push_back(lunaris::binds::keyName(mod->key()));active.push_back(mod->enabled());}if(names.empty()&&menu){names.push_back("Пример модуля");keys.push_back("R");active.push_back(true);}
 std::vector<h::keybinds::Row> rows;for(size_t i=0;i<names.size();++i)rows.push_back({names[i].c_str(),keys[i].c_str(),active[i]?1.f:0.f,1});if(!rows.empty()||menu){auto sz=h::keybinds::measure(m,rows.data(),(int)rows.size());ImVec2 pos{keys_pos.x*dpi,keys_pos.y*dpi};h::keybinds::draw(pos.x,pos.y,m,rows.data(),(int)rows.size(),1);region(pos,{pos.x+sz.w,pos.y+sz.h});keys_drag.update(pos,{pos.x+sz.w,pos.y+sz.h},menu,dpi,keys_pos);}}
 if(status_on){auto& m=h::style::metrics(static_cast<h::style::Size>(hud_sizes[2]));auto metrics=active_status(current.status,status_cold,status_hot);if(metrics.empty()&&menu)metrics={{"Радиация","Превью 7"},{"Комфорт","Превью 42%"}};if(!metrics.empty()){std::vector<h::keybinds::Row> rows;for(auto& metric:metrics)rows.push_back({metric.name.c_str(),metric.value.c_str(),1,1});auto sz=h::keybinds::measure(m,rows.data(),(int)rows.size(),"Status");ImVec2 pos{status_pos.x*dpi,status_pos.y*dpi};h::keybinds::draw(pos.x,pos.y,m,rows.data(),(int)rows.size(),1,"Status",h::style::Icon::Flask);region(pos,{pos.x+sz.w,pos.y+sz.h});status_drag.update(pos,{pos.x+sz.w,pos.y+sz.h},menu,dpi,status_pos);}}
 if(targethud_on&&(!current.target.name.empty()||menu)){auto& m=h::style::metrics(static_cast<h::style::Size>(hud_sizes[3]));h::targethud::Data d;d.name=current.target.name.empty()?"Превью цели":current.target.name.c_str();d.distance=current.target.distance;auto sz=h::targethud::measure(m,d);ImVec2 pos{target_pos.x*dpi,target_pos.y*dpi};h::targethud::draw(pos.x,pos.y,m,d,0,0,1);region(pos,{pos.x+sz.w,pos.y+sz.h});target_drag.update(pos,{pos.x+sz.w,pos.y+sz.h},menu,dpi,target_pos);}
}
}
