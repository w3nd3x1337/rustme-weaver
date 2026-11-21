#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/movement/freecam.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cfloat>
#include "client/modules/visuals/hands.hpp"

namespace client_gui::detail {
void save_config() {
    if (config_file.empty()) return;
    std::ofstream file(config_file);
    file << binding << ' ' << enabled->load() << ' ' << hud << ' ' << array_list << ' ' << line_width;
    for (float value : esp_color) file << ' ' << value;
    file << ' ' << esp_lines << ' ' << menu_dim << ' ' << color_choice;
    file << ' ' << arrows << ' ' << arrow_size << ' ' << arrow_radius << ' ' << aim_fov << ' ' << theme_index << '\n';
    file << "LUNARIS_UI_V10";for(int key:module_keys)file<<' '<<key;file<<'\n';
    file<<box_style<<' '<<esp_tags<<' '<<aim_part<<' '<<aim_smooth<<' '<<aim_on<<'\n';
    file<<arrow_mode<<' '<<tracer_width<<' '<<zoom_mode<<' '<<zoom_strength<<' '<<zoom_smoothing<<' '<<watermark_on<<' '<<keybinds_on<<' '<<status_on<<' '<<targethud_on<<' '<<hud_size<<' '<<keys_only_active<<'\n';
    namespace h=client_gui::hands;file<<h::enabled<<' '<<h::outline<<' '<<h::glow<<' '<<h::trail<<' '<<h::hide_original<<' '<<h::fill<<' '<<h::trail_mode<<' '<<h::trail_length<<' '<<h::opacity<<' '<<h::thickness<<' '<<h::radius<<' '<<h::brightness<<'\n';
    file<<no_render<<' '<<cancel_hurt<<'\n';
    file<<aim_draw_fov<<' '<<aim_always<<' '<<status_cold<<' '<<status_hot<<'\n';
    for(int size:hud_sizes)file<<size<<' ';file<<screen_walk_on<<' '<<screen_walk_only_gui<<' '<<aim_predict<<' '<<aim_predict_mode<<' '<<aim_predict_ms<<'\n';
    file<<no_recoil_on<<' '<<fullbright_on<<'\n';
    file<<aim_priority<<' '<<aim_multipoints<<'\n';
    file<<esp_item_icon<<' '<<esp_item_ammo<<' '<<esp_icon_size<<'\n';
    file<<client_gui::freecam::enabled<<' '<<client_gui::freecam::speed<<'\n';
    {namespace vm=client_gui::viewmodel;file<<"WEAVER_VIEWMODEL_V1 "<<vm::enabled<<' '<<vm::offset_x<<' '<<vm::offset_y<<' '<<vm::offset_z<<' '<<vm::scale<<' '<<vm::pitch<<' '<<vm::yaw<<' '<<vm::roll<<'\n';}
    {namespace pt=client_gui::particles;file<<"WEAVER_PARTICLES_V1 "<<pt::enabled<<' '<<pt::on_walk<<' '<<pt::on_players<<' '<<pt::on_idle<<' '<<pt::color_mode<<' '<<pt::shape<<' '<<pt::rate<<' '<<pt::size<<' '<<pt::lifetime<<' '<<pt::gravity<<' '<<pt::glow<<'\n';}
    {namespace fl=client_gui::fastloot;file<<"WEAVER_FASTLOOT_V2 "<<fl::enabled<<' '<<fl::rate<<' '<<fl::hold_shift<<' '<<fl::all_slots<<' '<<fl::activation<<' '<<module_keys[18]<<'\n';}
    file<<"WEAVER_TIMER_V1 "<<module_keys[19]<<' '<<client_gui::timer::multiplier<<'\n';
    file<<"WEAVER_SPRINT_V1 "<<module_keys[21]<<' '<<client_gui::movement_assist::auto_sprint<<'\n';
    file<<"WEAVER_AMBIENCE_V1 "<<module_keys[20]<<' '<<client_gui::ambience::enabled<<' '<<client_gui::ambience::preset<<' '<<client_gui::ambience::brightness<<' '<<client_gui::ambience::rotation<<'\n';
    file<<"WEAVER_FOV_V1 "<<module_keys[24]<<' '<<client_gui::fov::enabled<<' '<<client_gui::fov::degrees<<'\n';
    file<<"WEAVER_COLOR_V1 "<<module_keys[22]<<' '<<client_gui::saturation::enabled<<' '<<client_gui::saturation::strength<<' '<<module_keys[23]<<' '<<client_gui::aspect::enabled<<' '<<client_gui::aspect::ratio<<'\n';

}

void load_config() {
    std::ifstream file(config_file);
    int key = VK_MBUTTON;
    bool esp = true, show_hud = true, show_list = true;
    float width = 1.5f, color[4]{};
    if (!(file >> key >> esp >> show_hud >> show_list >> width >> color[0] >> color[1] >> color[2] >> color[3])) return;
    if (key < -2 || key > 255 || key == VK_INSERT || !std::isfinite(width)) return;
    for (float value : color) if (!std::isfinite(value) || value < 0 || value > 1) return;
    binding = key; enabled->store(esp); hud = show_hud; array_list = show_list;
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
    client_gui::freecam::enabled=false;client_gui::freecam::speed=8;module_keys[15]=0;
    bool version7=false,version8=false,version9=false,version10=false;
    if(file>>version){version10=version=="LUNARIS_UI_V10";version9=version10||version=="LUNARIS_UI_V9";version8=version9||version=="LUNARIS_UI_V8";version7=version8||version=="LUNARIS_UI_V7";if(version7)version="LUNARIS_UI_V6";}
    if((version=="LUNARIS_UI_V1"||version=="LUNARIS_UI_V2"||(version=="LUNARIS_UI_V3"||(version=="LUNARIS_UI_V4"||(version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6"))))) {
        aim_priority=1;aim_multipoints=true;
        if(version!="LUNARIS_UI_V5"&&version!="LUNARIS_UI_V6"){screen_walk_on=true;screen_walk_only_gui=true;aim_predict=false;aim_predict_mode=1;aim_predict_ms=150;}
        for(unsigned i=0;i<(version=="LUNARIS_UI_V6"?(version10?module_count:version9?16:15):version=="LUNARIS_UI_V5"?14:version=="LUNARIS_UI_V4"?13:version=="LUNARIS_UI_V3"?12:5);++i){int value=0;if(file>>value&&value>=-2&&value<255)module_keys[i]=value;}
        if(version=="LUNARIS_UI_V2"||(version=="LUNARIS_UI_V3"||(version=="LUNARIS_UI_V4"||(version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6")))){int mode=0,part=0;bool tags=true;float smooth=8;if(file>>mode>>tags>>part>>smooth&&std::isfinite(smooth)){box_style=std::clamp(mode,0,1);esp_tags=tags;aim_part=std::clamp(part,0,2);aim_smooth=std::clamp(smooth,1.0f,10.0f);bool active=false;if(file>>active)aim_on=active;}}
        if((version=="LUNARIS_UI_V3"||(version=="LUNARIS_UI_V4"||(version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6")))) {int mode=0,zm=0,sz=1;float w=1.5f,zs=4,sm=.2f;bool wm=true,kb=true,st=true,target_on=true,oa=false;
            if(file>>mode>>w>>zm>>zs>>sm>>wm>>kb>>st>>target_on>>sz>>oa&&std::isfinite(w)&&std::isfinite(zs)&&std::isfinite(sm)){arrow_mode=std::clamp(mode,0,1);tracer_width=std::clamp(w,1.f,4.f);zoom_mode=std::clamp(zm,0,1);zoom_strength=std::clamp(zs,1.f,20.f);zoom_smoothing=std::clamp(sm,0.f,1.f);watermark_on=wm;keybinds_on=kb;status_on=st;targethud_on=target_on;hud_size=std::clamp(sz,0,3);keys_only_active=oa;}
            namespace h=client_gui::hands;bool en=false,o=true,g=true,t=true,hidden=false;int fill=0,tm=0;float len=.55f,op=.8f,th=1.2f,rad=12,b=1.2f;
            if(file>>en>>o>>g>>t>>hidden>>fill>>tm>>len>>op>>th>>rad>>b&&std::isfinite(len)&&std::isfinite(op)&&std::isfinite(th)&&std::isfinite(rad)&&std::isfinite(b)){h::enabled=en;h::outline=o;h::glow=g;h::trail=t;h::hide_original=hidden;h::fill=std::clamp(fill,0,3);h::trail_mode=std::clamp(tm,0,1);h::trail_length=std::clamp(len,.2f,1.f);h::opacity=std::clamp(op,.1f,1.f);h::thickness=std::clamp(th,.5f,3.f);h::radius=std::clamp(rad,4.f,24.f);h::brightness=std::clamp(b,.3f,2.5f);}
            bool nr=false,ch=true;if(file>>nr>>ch){no_render=nr;cancel_hurt=ch;}
            if((version=="LUNARIS_UI_V4"||(version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6"))){bool fov=false,always=false;float cold=0,hot=40;if(file>>fov>>always>>cold>>hot&&std::isfinite(cold)&&std::isfinite(hot)){aim_draw_fov=fov;aim_always=always;status_cold=std::clamp(cold,-30.f,20.f);status_hot=std::clamp(hot,20.f,60.f);}}else {h::trail=false;aim_draw_fov=false;aim_always=false;status_cold=0;status_hot=40;}
            hud_sizes.fill(hud_size);
            if((version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6")){std::array<int,4> sizes{1,1,1,1};bool sw=true,only=true,predict=false;int mode=1;float lead=150;bool ok=true;for(int& value:sizes)if(!(file>>value))ok=false;if(ok&&file>>sw>>only>>predict>>mode>>lead&&std::isfinite(lead)){for(unsigned i=0;i<sizes.size();++i)hud_sizes[i]=std::clamp(sizes[i],0,3);screen_walk_on=sw;screen_walk_only_gui=only;aim_predict=predict;aim_predict_mode=std::clamp(mode,0,1);aim_predict_ms=std::clamp(lead,0.f,1000.f);}}
            if(version=="LUNARIS_UI_V6"){bool recoil=false,bright=false;if(file>>recoil>>bright){no_recoil_on=recoil;fullbright_on=bright;}}
            if(version7){int priority=1;bool multipoints=true;if(file>>priority>>multipoints){aim_priority=std::clamp(priority,0,2);aim_multipoints=multipoints;}}
            if(version8){bool icon=true,ammo=true;float size=36;if(file>>icon>>ammo>>size&&std::isfinite(size)){esp_item_icon=icon;esp_item_ammo=ammo;esp_icon_size=std::clamp(size,24.f,128.f);}}
            if(version9){bool on=false;float speed=8;if(file>>on>>speed&&std::isfinite(speed)){client_gui::freecam::enabled=on;client_gui::freecam::speed=std::clamp(speed,1.f,50.f);}}
        }
    } else {
        constexpr int old_themes[]{1,2,0,3,4,6};
        int selected=std::clamp(theme_index,0,5);set_theme(old_themes[selected]);
        module_keys[0]=binding.load();
    }

    if(version10){
    std::string tail;
    while(file>>tail){
        if(tail=="WEAVER_ITEM_V1"||tail=="WEAVER_ITEM_V2"||tail=="WEAVER_ITEM_V3"||tail=="WEAVER_ITEM_V4"){bool icon=true,ammo=true;float size=36;
            if(file>>icon>>ammo>>size&&std::isfinite(size)){esp_item_icon=icon;esp_item_ammo=ammo;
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
            pt::color_mode=std::clamp(mode,0,1);pt::shape=std::clamp(form,0,2);
            pt::rate=std::clamp(density,2.f,60.f);pt::size=std::clamp(radius,1.f,12.f);
            pt::lifetime=std::clamp(life,.3f,5.f);pt::gravity=std::clamp(fall,0.f,5.f);}}
        else if(tail=="WEAVER_FASTLOOT_V1"||tail=="WEAVER_FASTLOOT_V2"){namespace fl=client_gui::fastloot;
            bool on=false,shift=true,all=true;float speed=25;int activation=0,bind=0;
            if(!(file>>on>>speed>>shift))break;
            if(tail=="WEAVER_FASTLOOT_V2"&&!(file>>all>>activation>>bind))break;
            if(std::isfinite(speed)&&activation>=0&&activation<=1&&bind>=-2&&bind<255){fl::enabled=on;fl::rate=std::clamp(speed,2.f,40.f);fl::hold_shift=shift;fl::all_slots=all;fl::activation=activation;module_keys[18]=bind;}}
        else if(tail=="WEAVER_ASSIST_V1"){int retired=0,sprint=0;bool on=false;float speed=0,delay=0;
            if(file>>retired>>sprint>>on>>speed>>delay&&sprint>=-2&&sprint<255){module_keys[20]=0;module_keys[21]=sprint;client_gui::movement_assist::auto_sprint=on;}}
        else if(tail=="WEAVER_SPRINT_V1"){int key=0;bool on=false;if(file>>key>>on&&key>=-2&&key<255){module_keys[21]=key;client_gui::movement_assist::auto_sprint=on;}}
        else if(tail=="WEAVER_AMBIENCE_V1"){int key=0,mode=0;bool on=false;float light=1,angle=0;
            if(file>>key>>on>>mode>>light>>angle&&key>=-2&&key<255&&std::isfinite(light)&&std::isfinite(angle)){module_keys[20]=key;client_gui::ambience::enabled=on;client_gui::ambience::preset=std::clamp(mode,0,3);client_gui::ambience::brightness=std::clamp(light,.2f,1.5f);client_gui::ambience::rotation=std::clamp(angle,-180.f,180.f);}}
        else if(tail=="WEAVER_FOV_V1"){int key=0;bool on=false;float value=100;if(file>>key>>on>>value&&key>=-2&&key<255&&std::isfinite(value)){module_keys[24]=key;client_gui::fov::enabled=on;client_gui::fov::degrees=std::clamp(value,30.f,150.f);}}
        else if(tail=="WEAVER_COLOR_V1"){int color=0,aspect=0;bool on=false,wide=false;float strength=1.3f,ratio=1.333333f;
            if(file>>color>>on>>strength>>aspect>>wide>>ratio&&color>=-2&&color<255&&aspect>=-2&&aspect<255&&std::isfinite(strength)&&std::isfinite(ratio)){module_keys[22]=color;module_keys[23]=aspect;client_gui::saturation::enabled=on;client_gui::saturation::strength=std::clamp(strength,0.f,2.5f);client_gui::aspect::enabled=wide;client_gui::aspect::ratio=std::clamp(ratio,.8f,3.f);}}
        else if(tail=="WEAVER_TIMER_V1"){int bind=0;float speed=1.1f;
            if(file>>bind>>speed&&bind>=-2&&bind<255&&std::isfinite(speed)){module_keys[19]=bind;client_gui::timer::multiplier=std::clamp(speed,1.f,1.25f);}}
        else if(tail=="WEAVER_FREECAM_V1"){int bind=0;float speed=8;
            if(file>>bind>>speed&&bind>=-2&&bind<255&&std::isfinite(speed)){module_keys[15]=bind;client_gui::freecam::speed=std::clamp(speed,1.f,50.f);}}
        else break;
    }
    }
}


}
