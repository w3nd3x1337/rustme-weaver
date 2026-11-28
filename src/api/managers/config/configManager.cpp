#include "client/modules/display/hud.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/combat/friends.hpp"
#include <iomanip>
#include "client/modules/visuals/world_esp.hpp"
#include "client/modules/visuals/crosshair.hpp"
#include "client/modules/visuals/chams.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/saturation.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <cfloat>
#include "client/modules/movement/freecam.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/ui/Menu/weaverAdapter.hpp"
#include <stdexcept>

namespace client_gui::detail {
namespace {
std::filesystem::path named_path(const std::string& name){
 if(config_file.empty()||name.empty()||name.size()>80||name=="."||name==".."||name.find_first_of("\\/:*?\"<>|")!=std::string::npos||name.back()=='.'||name.back()==' ')throw std::runtime_error("Некорректное имя конфига");
 for(unsigned char c:name)if(c<32)throw std::runtime_error("Некорректное имя конфига");
 return config_file.parent_path()/L"configs"/(std::filesystem::u8path(name).wstring()+L".cfg");
}
struct ConfigPathScope{std::filesystem::path saved=config_file;~ConfigPathScope(){config_file=saved;}};
}
std::vector<std::string> named_configs(){
 std::vector<std::string> names;if(config_file.empty())return names;
 std::error_code error;auto folder=config_file.parent_path()/L"configs";
 for(std::filesystem::directory_iterator it(folder,error),end;!error&&it!=end;it.increment(error))if(it->is_regular_file()&&it->path().extension()==L".cfg")names.push_back(it->path().stem().u8string());
 std::sort(names.begin(),names.end());return names;
}
bool save_named_config(const std::string& name,std::string& error){
 try{auto path=named_path(name);std::filesystem::create_directories(path.parent_path());ConfigPathScope scope;config_file=path;save_config();
  if(!std::filesystem::exists(path)||!std::filesystem::file_size(path))throw std::runtime_error("Не удалось записать конфиг");error.clear();return true;
 }catch(const std::exception& e){error=e.what();return false;}
}
bool load_named_config(const std::string& name,std::string& error){
 try{auto path=named_path(name);if(!std::filesystem::is_regular_file(path))throw std::runtime_error("Конфиг не найден");
  {ConfigPathScope scope;config_file=path;load_config();}weaver_ui::initialize();save_config();error.clear();return true;
 }catch(const std::exception& e){error=e.what();return false;}
}
void save_config() {
    if (config_file.empty()) return;
    std::ofstream file(config_file);
    file << binding << ' ' << enabled->load() << ' ' << hud << ' ' << array_list << ' ' << line_width;
    for (float value : esp_color) file << ' ' << value;
    file << ' ' << esp_lines << ' ' << menu_dim << ' ' << color_choice;
    file << ' ' << arrows << ' ' << arrow_size << ' ' << arrow_radius << ' ' << aim_fov << ' ' << theme_index << '\n';
    file << "weaver_UI_V6";for(unsigned i=0;i<15;++i)file<<' '<<module_keys[i];file<<'\n';
    file<<box_style<<' '<<esp_tags<<' '<<aim_part<<' '<<aim_smooth<<' '<<aim_on<<'\n';
    file<<arrow_mode<<' '<<tracer_width<<' '<<zoom_mode<<' '<<zoom_strength<<' '<<zoom_smoothing<<' '<<watermark_on<<' '<<keybinds_on<<' '<<status_on<<' '<<targethud_on<<' '<<hud_size<<' '<<keys_only_active<<'\n';
    namespace h=client_gui::hands;file<<h::enabled<<' '<<h::outline<<' '<<h::glow<<' '<<h::trail<<' '<<h::hide_original<<' '<<h::fill<<' '<<h::trail_mode<<' '<<h::trail_length<<' '<<h::opacity<<' '<<h::thickness<<' '<<h::radius<<' '<<h::brightness<<'\n';
    file<<no_render<<' '<<cancel_hurt<<'\n';
    file<<aim_draw_fov<<' '<<aim_always<<' '<<status_cold<<' '<<status_hot<<'\n';
    for(int size:hud_sizes)file<<size<<' ';file<<screen_walk_on<<' '<<screen_walk_only_gui<<' '<<aim_predict<<' '<<aim_predict_mode<<' '<<aim_predict_ms<<'\n';
    file<<no_recoil_on<<' '<<fullbright_on<<'\n';
    file<<"WEAVER_AIM_V1 "<<aim_priority<<' '<<aim_multipoints<<'\n';
    file<<"WEAVER_SILENT_V1 "<<client_gui::aim::silent::enabled<<'\n';
    file<<"WEAVER_MENU_BLUR_V1 "<<menu_blur<<'\n';
    file<<"WEAVER_WORLDESP_ITEMS_V1 "<<client_gui::world_esp::items<<'\n';
    {namespace w=client_gui::world_esp;file<<"WEAVER_WORLDESP_V1 "<<module_keys[25]<<' '<<w::enabled<<' '<<w::corpses<<' '<<w::bags<<' '<<w::cupboards<<' '<<w::chests<<' '<<w::distance<<'\n';}
    {namespace c=client_gui::crosshair;file<<"WEAVER_CROSSHAIR_V1 "<<module_keys[28]<<' '<<c::enabled<<' '<<c::length<<' '<<c::gap<<' '<<c::speed<<' '<<c::opacity<<' '<<c::color_mode<<' '<<c::red<<' '<<c::green<<' '<<c::blue<<'\n';}
    {namespace c=client_gui::chams;file<<"WEAVER_CHAMS_V2 "<<module_keys[29]<<' '<<c::through_walls<<' '<<c::style<<' '<<c::opacity<<' '<<c::speed<<'\n';}
    file<<"WEAVER_FRIENDS_V1 "<<client_gui::friends::filter<<' '<<client_gui::friends::names.size();for(const auto& name:client_gui::friends::names)file<<' '<<std::quoted(name);file<<'\n';
    file<<"WEAVER_HITSOUND_V2 "<<module_keys[27]<<' '<<client_gui::hit_feedback::sound_enabled<<' '<<client_gui::hit_feedback::sound<<' '<<client_gui::hit_feedback::volume<<'\n';
    file<<"WEAVER_HITNOTICE_V1 "<<client_gui::hit_notification::enabled<<' '<<client_gui::hit_notification::duration<<' '<<client_gui::hit_notification::vertical<<'\n';
    file<<"WEAVER_PLAYERESP_V2 "<<esp_corners<<'\n';
    file<<"WEAVER_ITEM_V5 "<<esp_item_icon<<' '<<esp_icon_size<<'\n';
    {namespace vm=client_gui::viewmodel;file<<"WEAVER_VIEWMODEL_V1 "<<vm::enabled<<' '<<vm::offset_x<<' '<<vm::offset_y<<' '<<vm::offset_z<<' '<<vm::scale<<' '<<vm::pitch<<' '<<vm::yaw<<' '<<vm::roll<<'\n';}
    {namespace pt=client_gui::particles;file<<"WEAVER_PARTICLES_V1 "<<pt::enabled<<' '<<pt::on_walk<<' '<<pt::on_players<<' '<<pt::on_idle<<' '<<pt::color_mode<<' '<<pt::shape<<' '<<pt::rate<<' '<<pt::size<<' '<<pt::lifetime<<' '<<pt::gravity<<' '<<pt::glow<<'\n';}
    {namespace fl=client_gui::fastloot;file<<"WEAVER_FASTLOOT_V3 "<<fl::enabled<<' '<<fl::rate<<' '<<fl::hold_shift<<' '<<fl::all_slots<<' '<<fl::activation<<' '<<module_keys[18]<<'\n';}
    file<<"WEAVER_FASTSHOOT_V2 "<<module_keys[32]<<' '<<client_gui::fastshoot::multiplier<<' '<<client_gui::fastshoot::burst<<'\n';
    file<<"WEAVER_AUTOARMOR_V1 "<<client_gui::autoarmor::enabled<<' '<<module_keys[33]<<'\n';
    file<<"WEAVER_FASTLOOT_INSTANT_V1 "<<client_gui::fastloot::instant<<'\n';
    file<<"WEAVER_PREDICTION_V2 "<<aim_predict<<' '<<aim_predict_mode<<' '<<aim_predict_ms<<'\n';
    file<<"WEAVER_TIMER_V1 "<<module_keys[19]<<' '<<client_gui::timer::multiplier<<'\n';
    file<<"WEAVER_SPRINT_V1 "<<module_keys[21]<<' '<<client_gui::movement_assist::auto_sprint<<'\n';
    file<<"WEAVER_AMBIENCE_V1 "<<module_keys[20]<<' '<<client_gui::ambience::enabled<<' '<<client_gui::ambience::preset<<' '<<client_gui::ambience::brightness<<' '<<client_gui::ambience::rotation<<'\n';
    file<<"WEAVER_FOV_V1 "<<module_keys[24]<<' '<<client_gui::fov::enabled<<' '<<client_gui::fov::degrees<<'\n';
    file<<"WEAVER_COLOR_V1 "<<module_keys[22]<<' '<<client_gui::saturation::enabled<<' '<<client_gui::saturation::strength<<' '<<module_keys[23]<<' '<<client_gui::aspect::enabled<<' '<<client_gui::aspect::ratio<<'\n';
    file<<"WEAVER_FREECAM_V1 "<<module_keys[15]<<' '<<client_gui::freecam::speed<<'\n';
    file<<"WEAVER_AMBIENCE_TIME_V1 "<<client_gui::ambience::time_preset<<'\n';
    file<<"WEAVER_HUD_POSITIONS_V1 ";client_gui::display::save_positions(file);file<<'\n';
    file<<"WEAVER_HUD_ARRAY_POSITION_V1 ";client_gui::display::save_array_position(file);file<<'\n';
    file<<"WEAVER_MODULE_KEYS_V1";for(int key:module_keys)file<<' '<<key;file<<'\n';
}

void load_config() {
    std::ifstream file(config_file);
    int key = VK_MBUTTON;
    bool esp = true, show_hud = true, show_list = true;
    float width = 1.5f, color[4]{};
    if (!(file >> key >> esp >> show_hud >> show_list >> width >> color[0] >> color[1] >> color[2] >> color[3])) return;
    if (key < -2 || key > 255 || key == VK_INSERT || key == VK_RSHIFT || !std::isfinite(width)) return;
    for (float value : color) if (!std::isfinite(value) || value < 0 || value > 1) return;
    binding = key; enabled->store(esp); hud = show_hud; array_list = show_list;
    client_gui::aim::silent::set_enabled(false);
    esp_corners=false;
    line_width = std::clamp(width, 1.0f, 4.0f);
    std::copy(std::begin(color), std::end(color), esp_color);
    bool lines=true,dim=true;
    int selected=0;
    if (file >> lines >> dim >> selected) {
        esp_lines=lines;menu_dim=dim;color_choice=std::clamp(selected,0,4);
    }
    bool show_arrows=true;float size=12,radius=90,fov=60;int theme=0;
    if(file>>show_arrows>>size>>radius>>fov>>theme) {
        if(std::isfinite(size)&&std::isfinite(radius)&&std::isfinite(fov)) {
            arrows=show_arrows;arrow_size=std::clamp(size,5.0f,30.0f);arrow_radius=std::clamp(radius,25.0f,250.0f);aim_fov=std::clamp(fov,1.0f,180.0f);set_theme(theme);
        }
    }
    std::string version;
    if(file>>version&&(version=="weaver_UI_V1"||version=="weaver_UI_V2"||(version=="weaver_UI_V3"||(version=="weaver_UI_V4"||(version=="weaver_UI_V5"||version=="weaver_UI_V6"))))) {
        if(version!="weaver_UI_V5"&&version!="weaver_UI_V6"){screen_walk_on=true;screen_walk_only_gui=true;aim_predict=false;aim_predict_mode=1;aim_predict_ms=150;}
        for(unsigned i=0;i<(version=="weaver_UI_V6"?15:version=="weaver_UI_V5"?14:version=="weaver_UI_V4"?13:version=="weaver_UI_V3"?12:5);++i){int value=0;if(file>>value&&value>=-2&&value<255)module_keys[i]=value;}
        if(version=="weaver_UI_V2"||(version=="weaver_UI_V3"||(version=="weaver_UI_V4"||(version=="weaver_UI_V5"||version=="weaver_UI_V6")))){int mode=0,part=0;bool tags=true;float smooth=8;if(file>>mode>>tags>>part>>smooth&&std::isfinite(smooth)){box_style=std::clamp(mode,0,1);esp_tags=tags;aim_part=std::clamp(part,0,2);aim_smooth=std::clamp(smooth,1.0f,10.0f);bool active=false;if(file>>active)aim_on=active;}}
        if((version=="weaver_UI_V3"||(version=="weaver_UI_V4"||(version=="weaver_UI_V5"||version=="weaver_UI_V6")))) {int mode=0,zm=0,sz=1;float w=1.5f,zs=4,sm=.2f;bool wm=true,kb=true,st=true,target_on=true,oa=false;
            if(file>>mode>>w>>zm>>zs>>sm>>wm>>kb>>st>>target_on>>sz>>oa&&std::isfinite(w)&&std::isfinite(zs)&&std::isfinite(sm)){arrow_mode=std::clamp(mode,0,1);tracer_width=std::clamp(w,1.f,4.f);zoom_mode=std::clamp(zm,0,1);zoom_strength=std::clamp(zs,1.f,20.f);zoom_smoothing=std::clamp(sm,0.f,1.f);watermark_on=wm;keybinds_on=kb;status_on=st;targethud_on=target_on;hud_size=std::clamp(sz,0,3);keys_only_active=oa;}
            namespace h=client_gui::hands;bool en=false,o=true,g=true,t=true,hidden=false;int fill=0,tm=0;float len=.55f,op=.8f,th=1.2f,rad=12,b=1.2f;
            if(file>>en>>o>>g>>t>>hidden>>fill>>tm>>len>>op>>th>>rad>>b&&std::isfinite(len)&&std::isfinite(op)&&std::isfinite(th)&&std::isfinite(rad)&&std::isfinite(b)){h::enabled=en;h::outline=o;h::glow=g;h::trail=t;h::hide_original=hidden;h::fill=std::clamp(fill,0,3);h::trail_mode=std::clamp(tm,0,1);h::trail_length=std::clamp(len,.2f,1.f);h::opacity=std::clamp(op,.1f,1.f);h::thickness=std::clamp(th,.5f,3.f);h::radius=std::clamp(rad,4.f,24.f);h::brightness=std::clamp(b,.3f,2.5f);}
            bool nr=false,ch=true;if(file>>nr>>ch){no_render=nr;cancel_hurt=ch;}
            if((version=="weaver_UI_V4"||(version=="weaver_UI_V5"||version=="weaver_UI_V6"))){bool fov=false,always=false;float cold=0,hot=40;if(file>>fov>>always>>cold>>hot&&std::isfinite(cold)&&std::isfinite(hot)){aim_draw_fov=fov;aim_always=always;status_cold=std::clamp(cold,-30.f,20.f);status_hot=std::clamp(hot,20.f,60.f);}}else {h::trail=false;aim_draw_fov=false;aim_always=false;status_cold=0;status_hot=40;}
            hud_sizes.fill(hud_size);
            if((version=="weaver_UI_V5"||version=="weaver_UI_V6")){std::array<int,4> sizes{1,1,1,1};bool sw=true,only=true,predict=false;int mode=1;float lead=150;bool ok=true;for(int& value:sizes)if(!(file>>value))ok=false;if(ok&&file>>sw>>only>>predict>>mode>>lead&&std::isfinite(lead)){for(unsigned i=0;i<sizes.size();++i)hud_sizes[i]=std::clamp(sizes[i],0,3);screen_walk_on=sw;screen_walk_only_gui=only;aim_predict=predict;aim_predict_mode=std::clamp(mode,0,1);aim_predict_ms=std::clamp(lead,0.f,1000.f);}}
            if(version=="weaver_UI_V6"){bool recoil=false,bright=false;if(file>>recoil>>bright){no_recoil_on=recoil;fullbright_on=bright;}}
        }
    } else {
        constexpr int old_themes[]{1,2,0,3,4,6};
        int selected=std::clamp(theme_index,0,5);set_theme(old_themes[selected]);
        module_keys[0]=binding.load();
    }
    // Настройки иконки предмета дописаны отдельной строкой, чтобы старые конфиги читались как раньше.
    client_gui::friends::names.clear();
    // The old fixed-time predictor is migrated once; V2 preserves later choices.
    aim_predict=true;aim_predict_mode=0;aim_predict_ms=0;
    std::string tail;
    while(file>>tail){
        if(tail=="WEAVER_ITEM_V1"||tail=="WEAVER_ITEM_V2"||tail=="WEAVER_ITEM_V3"||tail=="WEAVER_ITEM_V4"){bool icon=true,ammo=true;float size=36;
            if(file>>icon>>ammo>>size&&std::isfinite(size)){esp_item_icon=icon;
                // Записи первой версии писались с мелким размером по умолчанию, поэтому
                // для них размер берётся новый, а не сохранённый.
                esp_icon_size=tail=="WEAVER_ITEM_V4"?std::clamp(size,24.f,128.f):36.f;}}
        else if(tail=="WEAVER_VIEWMODEL_V1"){namespace vm=client_gui::viewmodel;
        bool on=false;float x=0,y=0,z=0,scale=1,pitch=0,yaw=0,roll=0;
        if(file>>on>>x>>y>>z>>scale>>pitch>>yaw>>roll&&std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)&&std::isfinite(scale)&&std::isfinite(pitch)&&std::isfinite(yaw)&&std::isfinite(roll)){
            vm::enabled=on;vm::offset_x=std::clamp(x,-1.f,1.f);vm::offset_y=std::clamp(y,-1.f,1.f);vm::offset_z=std::clamp(z,-1.f,1.f);
            vm::scale=std::clamp(scale,.3f,3.f);vm::pitch=std::clamp(pitch,-180.f,180.f);vm::yaw=std::clamp(yaw,-180.f,180.f);vm::roll=std::clamp(roll,-180.f,180.f);}}
        else if(tail=="WEAVER_PARTICLES_V1"){namespace pt=client_gui::particles;
        bool on=false,walk=true,players=true,idle=false,shine=false;int mode=1,form=0;float density=14,radius=3.5f,life=1.6f,fall=1.2f;
        if(file>>on>>walk>>players>>idle>>mode>>form>>density>>radius>>life>>fall>>shine&&std::isfinite(density)&&std::isfinite(radius)&&std::isfinite(life)&&std::isfinite(fall)){
            pt::enabled=on;pt::on_walk=walk;pt::on_players=players;pt::on_idle=idle;pt::glow=shine;
            pt::color_mode=std::clamp(mode,0,1);pt::shape=std::clamp(form,0,10);
            pt::rate=std::clamp(density,2.f,60.f);pt::size=std::clamp(radius,1.f,12.f);
            pt::lifetime=std::clamp(life,.3f,5.f);pt::gravity=std::clamp(fall,0.f,5.f);}}
        else if(tail=="WEAVER_FASTLOOT_V1"||tail=="WEAVER_FASTLOOT_V2"||tail=="WEAVER_FASTLOOT_V3"){namespace fl=client_gui::fastloot;
            bool on=false,shift=true,all=true;float speed=25;int activation=0,bind=0;
            if(!(file>>on>>speed>>shift))break;
            if(tail!="WEAVER_FASTLOOT_V1"&&!(file>>all>>activation>>bind))break;
            if(std::isfinite(speed)&&activation>=0&&activation<=2&&bind>=-2&&bind<255){fl::enabled=on;fl::rate=std::clamp(speed,2.f,40.f);fl::hold_shift=shift;fl::all_slots=all;fl::activation=tail=="WEAVER_FASTLOOT_V3"?activation:2;module_keys[18]=bind;}}
        else if(tail=="WEAVER_ASSIST_V1"){int retired=0,sprint=0;bool on=false;float speed=0,delay=0;
            if(file>>retired>>sprint>>on>>speed>>delay&&sprint>=-2&&sprint<255){module_keys[20]=0;module_keys[21]=sprint;client_gui::movement_assist::auto_sprint=on;}}
        else if(tail=="WEAVER_SPRINT_V1"){int key=0;bool on=false;if(file>>key>>on&&key>=-2&&key<255){module_keys[21]=key;client_gui::movement_assist::auto_sprint=on;}}
        else if(tail=="WEAVER_AMBIENCE_V1"){int key=0,mode=0;bool on=false;float light=1,angle=0;
            if(file>>key>>on>>mode>>light>>angle&&key>=-2&&key<255&&std::isfinite(light)&&std::isfinite(angle)){module_keys[20]=key;client_gui::ambience::enabled=on;client_gui::ambience::preset=std::clamp(mode,0,4);client_gui::ambience::brightness=std::clamp(light,.2f,1.5f);client_gui::ambience::rotation=std::clamp(angle,-180.f,180.f);}}
        else if(tail=="WEAVER_FOV_V1"){int key=0;bool on=false;float value=100;if(file>>key>>on>>value&&key>=-2&&key<255&&std::isfinite(value)){module_keys[24]=key;client_gui::fov::enabled=on;client_gui::fov::degrees=std::clamp(value,30.f,150.f);}}
        else if(tail=="WEAVER_COLOR_V1"){int color=0,aspect=0;bool on=false,wide=false;float strength=1.3f,ratio=1.333333f;
            if(file>>color>>on>>strength>>aspect>>wide>>ratio&&color>=-2&&color<255&&aspect>=-2&&aspect<255&&std::isfinite(strength)&&std::isfinite(ratio)){module_keys[22]=color;module_keys[23]=aspect;client_gui::saturation::enabled=on;client_gui::saturation::strength=std::clamp(strength,0.f,2.5f);client_gui::aspect::enabled=wide;client_gui::aspect::ratio=std::clamp(ratio,.8f,3.f);}}
        else if(tail=="WEAVER_FASTSHOOT_V1"||tail=="WEAVER_FASTSHOOT_V2"){
            int key=0;float scale=1.25f;if(!(file>>key>>scale))break;
            if(key>=-2&&key<=255&&key!=VK_INSERT&&key!=VK_RSHIFT&&std::isfinite(scale)){module_keys[32]=key;client_gui::fastshoot::multiplier=std::clamp(scale,1.f,2.f);}
            if(tail=="WEAVER_FASTSHOOT_V2"){int count=1;if(!(file>>count))break;client_gui::fastshoot::burst=std::clamp(count,1,8);}client_gui::fastshoot::enabled=false;
        }
        else if(tail=="WEAVER_AUTOARMOR_V1"){bool on=false;int key=0;if(file>>on>>key&&key>=-2&&key<=255){client_gui::autoarmor::enabled=on;module_keys[33]=key;}}
        else if(tail=="WEAVER_FASTLOOT_INSTANT_V1"){file>>client_gui::fastloot::instant;}
        else if(tail=="WEAVER_PREDICTION_V2"){bool on=true;int mode=0;float correction=0;if(file>>on>>mode>>correction&&std::isfinite(correction)){aim_predict=on;aim_predict_mode=std::clamp(mode,0,1);aim_predict_ms=std::clamp(correction,0.f,1000.f);}}
        else if(tail=="WEAVER_CHAMS_V1"||tail=="WEAVER_CHAMS_V2"){
            namespace c=client_gui::chams;int key=0,mode=0;float opacity=.65f,speed=1;bool walls=true;
            if(!(file>>key))break;if(tail=="WEAVER_CHAMS_V2"&&!(file>>walls))break;
            if(file>>mode>>opacity>>speed&&key>=-2&&key<255&&std::isfinite(opacity)&&std::isfinite(speed)){
                module_keys[29]=key;c::through_walls=walls;c::style=std::clamp(mode,0,2);c::opacity=std::clamp(opacity,0.f,1.f);c::speed=std::clamp(speed,.1f,4.f);
            }
            c::enabled=false;
        }
        else if(tail=="WEAVER_CROSSHAIR_V1"){
            namespace c=client_gui::crosshair;int key=0,mode=2;bool on=true;float length=190,gap=15,speed=12,opacity=1,r=255,g=255,b=255;
            if(file>>key>>on>>length>>gap>>speed>>opacity>>mode>>r>>g>>b && key>=-2&&key<255&&std::isfinite(length)&&std::isfinite(gap)&&std::isfinite(speed)&&std::isfinite(opacity)&&std::isfinite(r)&&std::isfinite(g)&&std::isfinite(b)){
                module_keys[28]=key;c::enabled=on;c::length=std::clamp(length,0.f,500.f);c::gap=std::clamp(gap,0.f,500.f);c::speed=std::clamp(speed,3.f,20.f);c::opacity=std::clamp(opacity,0.f,1.f);c::color_mode=std::clamp(mode,0,3);c::red=std::clamp(r,0.f,255.f);c::green=std::clamp(g,0.f,255.f);c::blue=std::clamp(b,0.f,255.f);
            }
        }
        else if(tail=="WEAVER_AIM_V1"){int priority=1;bool multipoints=true;if(file>>priority>>multipoints){aim_priority=std::clamp(priority,0,2);aim_multipoints=multipoints;}}
        else if(tail=="WEAVER_SILENT_V1"){bool on=false;if(file>>on)client_gui::aim::silent::set_enabled(on);}
        else if(tail=="WEAVER_MENU_BLUR_V1"){float value=.3f;if(file>>value&&std::isfinite(value))menu_blur=std::clamp(value,0.f,1.f);}
        else if(tail=="WEAVER_WORLDESP_ITEMS_V1"){file>>client_gui::world_esp::items;}
        else if(tail=="WEAVER_WORLDESP_V1"){namespace w=client_gui::world_esp;int key=0;bool on=false,c=true,b=true,t=true,ch=true;float d=150;if(file>>key>>on>>c>>b>>t>>ch>>d&&key>=-2&&key<255&&std::isfinite(d)){module_keys[25]=key;w::enabled=on;w::corpses=c;w::bags=b;w::cupboards=t;w::chests=ch;w::distance=std::clamp(d,10.f,500.f);}}
        else if(tail=="WEAVER_FRIENDS_V1"){bool on=true;unsigned count=0;if(!(file>>on>>count)||count>256)break;client_gui::friends::filter=on;for(unsigned i=0;i<count;++i){std::string name;if(!(file>>std::quoted(name)))break;client_gui::friends::add(name);}}
        else if(tail=="WEAVER_HITSOUND_V1"||tail=="WEAVER_HITSOUND_V2"){int key=0,sound=0;bool on=false;float volume=70;if(!(file>>key>>on>>sound))break;if(tail=="WEAVER_HITSOUND_V2"&&!(file>>volume))break;if(key>=-2&&key<255&&std::isfinite(volume)){module_keys[27]=key;client_gui::hit_feedback::sound_enabled=on;client_gui::hit_feedback::sound=std::clamp(sound,0,client_gui::hit_feedback::sound_count-1);client_gui::hit_feedback::volume=std::clamp(volume,0.f,100.f);}}
        else if(tail=="WEAVER_HITNOTICE_V1"){bool on=true;float time=2.2f,y=58;if(file>>on>>time>>y&&std::isfinite(time)&&std::isfinite(y)){client_gui::hit_notification::enabled=on;client_gui::hit_notification::duration=std::clamp(time,1.f,5.f);client_gui::hit_notification::vertical=std::clamp(y,20.f,85.f);}}
        else if(tail=="WEAVER_HPBAR_V1"){bool removed=false;file>>removed;}
        else if(tail=="WEAVER_PLAYERESP_V2"){bool corners=false;if(file>>corners)esp_corners=corners;}
        else if(tail=="WEAVER_ITEM_V5"){bool icon=true;float size=36;if(file>>icon>>size&&std::isfinite(size)){esp_item_icon=icon;esp_icon_size=std::clamp(size,24.f,128.f);}}
        else if(tail=="WEAVER_TIMER_V1"){int bind=0;float speed=1.1f;
            if(file>>bind>>speed&&bind>=-2&&bind<255&&std::isfinite(speed)){module_keys[19]=bind;client_gui::timer::multiplier=std::clamp(speed,1.f,1.25f);}}
        else if(tail=="WEAVER_FREECAM_V1"){int bind=0;float speed=8;
            if(file>>bind>>speed&&bind>=-2&&bind<255&&std::isfinite(speed)){module_keys[15]=bind;client_gui::freecam::speed=std::clamp(speed,1.f,50.f);}}
        else if(tail=="WEAVER_AMBIENCE_TIME_V1"){int mode=0;if(file>>mode)client_gui::ambience::time_preset=std::clamp(mode,0,3);}
        else if(tail=="WEAVER_HUD_POSITIONS_V1"){if(!client_gui::display::load_positions(file))break;}
        else if(tail=="WEAVER_HUD_ARRAY_POSITION_V1"){if(!client_gui::display::load_array_position(file))break;}
        else if(tail=="WEAVER_MODULE_KEYS_V1"){
            auto keys=module_keys;bool valid=true;std::string row;std::getline(file,row);std::istringstream values(row);unsigned count=0;int key=0;
            while(values>>key){if(count>=keys.size()||key< -2||key>255){valid=false;break;}keys[count++]=key;}
            if(!valid||count<33)break;module_keys=keys;binding.store(module_keys[0]);
        }
        else break;
    }
    // Free camera always starts disabled after injection.
    client_gui::freecam::enabled=false;
    client_gui::timer::enabled=false;

}


}
