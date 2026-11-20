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
    file << "LUNARIS_UI_V9";for(int key:module_keys)file<<' '<<key;file<<'\n';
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
    bool version7=false,version8=false,version9=false;
    if(file>>version){version9=version=="LUNARIS_UI_V9";version8=version9||version=="LUNARIS_UI_V8";version7=version8||version=="LUNARIS_UI_V7";if(version7)version="LUNARIS_UI_V6";}
    if((version=="LUNARIS_UI_V1"||version=="LUNARIS_UI_V2"||(version=="LUNARIS_UI_V3"||(version=="LUNARIS_UI_V4"||(version=="LUNARIS_UI_V5"||version=="LUNARIS_UI_V6"))))) {
        aim_priority=1;aim_multipoints=true;
        if(version!="LUNARIS_UI_V5"&&version!="LUNARIS_UI_V6"){screen_walk_on=true;screen_walk_only_gui=true;aim_predict=false;aim_predict_mode=1;aim_predict_ms=150;}
        for(unsigned i=0;i<(version=="LUNARIS_UI_V6"?(version9?module_count:15):version=="LUNARIS_UI_V5"?14:version=="LUNARIS_UI_V4"?13:version=="LUNARIS_UI_V3"?12:5);++i){int value=0;if(file>>value&&value>=-2&&value<255)module_keys[i]=value;}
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

}


}
