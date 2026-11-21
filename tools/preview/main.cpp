#include "client/modules/movement/freecam.hpp"
#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/render/renderer.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "imgui.h"
#include <gl/GL.h>
#include <vector>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "client/ui/Menu/lunarisAdapter.hpp"
#include "client/render/ttf_font.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include <sstream>
#include "util/color/themeUtil.hpp"

int movement_down=0,movement_up=0;
LRESULT CALLBACK preview_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    if(wparam=='W'){if(message==WM_KEYDOWN)++movement_down;if(message==WM_KEYUP)++movement_up;}
    if (message == WM_CLOSE) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(window,message,wparam,lparam);
}

bool screenshot(const char* file) {
    constexpr int width=1305,height=740,stride=(width*3+3)&~3;
    std::vector<unsigned char> pixels(stride*height);
    glPixelStorei(GL_PACK_ALIGNMENT,4); glReadBuffer(GL_BACK);
    glReadPixels(0,0,width,height,0x80E0,GL_UNSIGNED_BYTE,pixels.data());
    BITMAPFILEHEADER header{}; header.bfType=0x4D42; header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER); header.bfSize=header.bfOffBits+static_cast<DWORD>(pixels.size());
    BITMAPINFOHEADER info{}; info.biSize=sizeof(info); info.biWidth=width; info.biHeight=height; info.biPlanes=1; info.biBitCount=24; info.biSizeImage=static_cast<DWORD>(pixels.size());
    std::ofstream stream(file,std::ios::binary);
    stream.write(reinterpret_cast<char*>(&header),sizeof(header)); stream.write(reinterpret_cast<char*>(&info),sizeof(info)); stream.write(reinterpret_cast<char*>(pixels.data()),pixels.size());
    return stream.good();
}

int main(int argc,char** argv) {
    bool verify=argc>1&&std::string(argv[1])=="--verify";
    bool capture=verify||(argc>1&&std::string(argv[1])=="--capture");
    WNDCLASSW wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=preview_proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"WeaverPreview";
    RegisterClassW(&wc);
    RECT rect{0,0,1305,740};AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
    HWND window=CreateWindowW(wc.lpszClassName,L"weaver",WS_OVERLAPPEDWINDOW,100,100,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,wc.hInstance,nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR format{};format.nSize=sizeof(format);format.nVersion=1;format.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;format.iPixelType=PFD_TYPE_RGBA;format.cColorBits=24;format.cDepthBits=24;
    int pixel_format=ChoosePixelFormat(dc,&format);
    if(!window||!pixel_format||!SetPixelFormat(dc,pixel_format,&format))return 1;
    HGLRC context=wglCreateContext(dc);
    if(!context||!wglMakeCurrent(dc,context))return 2;
    std::atomic<bool> esp{true};
    unsigned last_arrows=0;
    auto frame=[&]() {
        if(capture)Sleep(16);
        RECT client{};GetClientRect(window,&client);glViewport(0,0,client.right,client.bottom);
        glClearColor(.08f,.12f,.23f,1);glClear(GL_COLOR_BUFFER_BIT);
        if(!client_gui::begin_frame(dc,{},esp))throw std::runtime_error("ImGui initialization failed");
        last_arrows=client_gui::draw_arrows({{0,-10},{10,0},{0,10},{-10,0}});
        if(esp.load()){std::array<double,16> model{1,0,0,0,0,1,0,0,0,0,1,0,-.9,-.9,-5,1};std::array<double,16> projection{740.0/1305,0,0,0,0,1,0,0,0,0,-1.002,-1,0,0,-.2002,0};client_gui::draw_box(model,projection,{0,0,client.right,client.bottom},.6,1.8,.6,"Preview");client_gui::aim::draw_fov(projection);}
        client_gui::end_frame();
    };
    auto require=[](bool condition,const char* message){if(!condition)throw std::runtime_error(message);};
    auto click=[&](int x,int y,UINT down=WM_LBUTTONDOWN,UINT up=WM_LBUTTONUP,WPARAM button=MK_LBUTTON){
        LPARAM pos=MAKELPARAM(x,y);
        SendMessageW(window,WM_MOUSEMOVE,0,pos);frame();
        SendMessageW(window,down,button,pos);frame();
        SendMessageW(window,up,0,pos);frame();frame();
    };
    int result=0;
    try {
        frame();
        require(client_gui::detail::regular->FindGlyphNoFallback(0x041c)!=nullptr,"Cyrillic font glyph missing");
        for(unsigned code:{0xe000u,0xe001u,0xe002u,0xe003u,0xe004u,0xe005u,0xe006u,0xe007u,0xe008u})require(client_gui::detail::icons->FindGlyphNoFallback(static_cast<ImWchar>(code))!=nullptr,"Category icon missing");
        SendMessageW(window,WM_KEYDOWN,VK_INSERT,0);SendMessageW(window,WM_KEYUP,VK_INSERT,0);
        require(client_gui::is_open(),"Insert did not open menu");
        for(int i=0;i<3;++i)frame();
        SendMessageW(window,WM_KEYDOWN,VK_INSERT,0);SendMessageW(window,WM_KEYUP,VK_INSERT,0);
        require(!client_gui::is_open(),"Insert did not close menu");
        client_gui::set_open(true);
        if(capture) {
            using namespace client_gui::detail;
            for(int vk=1;vk<256;++vk)lunaris::binds::keyEvent(vk,false);
            auto settle=[&](int count=12){for(int i=0;i<count;++i)frame();};
            auto key=[&](int value){SendMessageW(window,WM_KEYDOWN,value,0);frame();SendMessageW(window,WM_KEYUP,value,0);frame();};
            std::filesystem::path output=argc>2?argv[2]:"menu.bmp";
            auto snap=[&](const char* name){frame();if(!verify)require(screenshot((output.parent_path()/name).string().c_str()),"Screenshot failed");};
            settle();
            {screen_walk_on=true;frame();int down=movement_down,up=movement_up;key('W');require(movement_down==down+1&&movement_up==up+1,"Client GUI swallowed movement keys");screen_walk_on=false;frame();down=movement_down;up=movement_up;key('W');require(movement_down==down&&movement_up==up+1,"Disabled ScreenWalk forwarded movement down or swallowed release");screen_walk_on=true;frame();auto* module=lunaris::modules::find("Arrows");int saved=module->key();lunaris::binds::beginCapture(module);settle(3);down=movement_down;key('W');require(module->key()=='W'&&movement_down==down,"Binding capture leaked movement to game");module->setKey(saved);frame();}
            require(std::string(lunaris::ttf::faceName(regular))=="Cabin-Italic-TTF.ttf","Lunaris source UI font was substituted");
            require(std::string(lunaris::ttf::faceName(icons))=="lunaris_icons.ttf","Lunaris icon font was substituted");
            require(lunaris::theme::count()==16,"Original theme set missing");
            require(lunaris::modules::all().size()==module_count,"Module adapter registry mismatch");
            for(auto* module:lunaris::modules::all())for(const auto& setting:module->settings())require(setting->type!=lunaris::SettingType::Bind&&std::string(setting->name)!="Цвет","Legacy bind/color setting is still present");
            {const char* modules[]{"Watermark","Keybinds","Status","TargetHUD"};hud_sizes.fill(1);for(int i=0;i<4;++i){auto* m=lunaris::modules::find(modules[i]);lunaris::EnumSetting* size=nullptr;for(auto& setting:m->settings())if(std::string(setting->name)=="Размер")size=dynamic_cast<lunaris::EnumSetting*>(setting.get());require(size!=nullptr,"HUD size setting missing");size->set(3);for(int j=0;j<4;++j)require(hud_sizes[j]==(i==j?3:1),"HUD size leaked to another element");size->set(1);}}
            auto* esp_module=lunaris::modules::find("PlayerESP");
            auto* arrow_module=lunaris::modules::find("Arrows");
            auto* recoil_module=lunaris::modules::find("NoRecoil");require(recoil_module!=nullptr,"NoRecoil module missing");recoil_module->setEnabled(true);require(recoil_module->enabled(),"NoRecoil toggle failed");recoil_module->setEnabled(false);
            SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(600,600));settle();
            auto brightness=[](int x,int y){unsigned char pixel[3]{};glReadBuffer(GL_BACK);glReadPixels(x,740-y,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);return int(pixel[0])+pixel[1]+pixel[2];};
            int idle=brightness(880,79),other=brightness(880,109);
            SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(880,79));settle();
            require(std::abs(brightness(880,79)-idle)>8,"Lunaris hover animation did not render");
            require(std::abs(brightness(880,109)-other)<8,"Another row changed without hover");
            click(800,319);require(!esp.load()&&last_arrows==4,"ESP toggle interfered with Arrows");
            click(800,319);require(esp.load(),"ESP toggle on failed");
            click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);settle(3);
            require(lunaris::binds::captureTarget()==esp_module,"SCM did not start original module binding");
            key('K');require(esp_module->key()=='K',"Module key capture failed");
            click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);settle(3);key(VK_ESCAPE);require(esp_module->key()==0,"Esc must clear binding like Lunaris");
            click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);settle(3);key(VK_DELETE);require(esp_module->key()==0,"Delete must clear module binding");
            click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);settle(3);SendMessageW(window,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);frame();require(esp_module->key()==-1,"Wheel binding extension failed");
            click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);settle(3);click(800,319,WM_MBUTTONDOWN,WM_MBUTTONUP,MK_MBUTTON);require(!lunaris::binds::captureTarget()&&esp_module->key()==-1,"SCM must cancel capture");
            click(800,319,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();
            click(890,350);settle();require(!esp_lines,"Source checkbox off failed");click(890,350);settle();require(esp_lines,"Source checkbox on failed");
            click(885,444);require(line_width>3,"Source thickness slider failed");
            click(815,493);require(esp_color[3]>.4f&&esp_color[3]<.7f,"Source alpha slider failed");
            click(800,378);settle();click(770,404);settle();require(box_style==1,"Box mode selector failed");snap("settings-expanded.bmp");
            click(800,378);settle();snap("settings.bmp");click(800,319,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();
            click(800,109);require(last_arrows==0,"Arrows toggle off failed");click(800,109);require(last_arrows==4,"Arrows toggle on failed");
            click(800,109,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();click(885,150);require(arrow_size>20,"Arrow size source slider failed");click(885,199);require(arrow_radius>200,"Arrow radius source slider failed");snap("arrows.bmp");click(800,109,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();
            const char* names[]{"Arrows","ArrayList","ClickGui","AimBot"};const int keys[]{'P','L','G','O'};
            for(int i=0;i<4;++i){auto* module=lunaris::modules::find(names[i]);lunaris::binds::beginCapture(module);settle(3);key(keys[i]);if(module->key()!=keys[i])std::cerr<<"Binding "<<names[i]<<" expected="<<keys[i]<<" actual="<<module->key()<<std::endl;require(module->key()==keys[i],"Per-module binding failed");}
            arrow_module->updateBind(false,true,true);frame();require(!arrows,"Bound module toggle off failed");arrow_module->updateBind(false,true,true);frame();require(arrows,"Bound module toggle on failed");
            for(int i=0;i<16;++i){click(i<8?300:405,397+(i%8)*24);require(lunaris::theme::current()==i,"Original theme cell failed");}
            snap("theme-frost.bmp");click(300,421);require(theme_index==1,"Default Azure theme failed");snap("themes.bmp");
            click(80,79,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();click(200,120);require(aim_fov>100,"AimBot FOV setting failed");click(80,159);settle();click(110,185);require(aim_part==1,"Aim body selector failed");click(80,159);settle();click(80,189);settle();click(65,215);require(aim_priority==0,"Aim priority selector failed");click(80,189);settle();click(210,219);require(!aim_multipoints,"Multipoints did not disable");click(210,219);require(aim_multipoints,"Multipoints did not enable");click(200,257);require(aim_smooth>8,"Aim Smooth slider failed");click(80,79);require(aim_on&&lunaris::modules::find("AimBot")->enabled(),"Aim activation toggle failed");click(210,294);require(aim_draw_fov,"Draw FOV checkbox failed");click(210,324);require(aim_always,"Always aim checkbox failed");snap("aimbot.bmp");{float saved=aim_fov;aim_fov=60;snap("fov-circle.bmp");aim_fov=saved;}click(210,294);click(210,324);click(80,79);require(!aim_on,"Aim disable failed");click(80,79,WM_RBUTTONDOWN,WM_RBUTTONUP,MK_RBUTTON);settle();
            wchar_t temp_directory[MAX_PATH]{},temp_name[MAX_PATH]{};DWORD temp_length=GetTempPathW(MAX_PATH,temp_directory);require(temp_length>0&&temp_length<MAX_PATH&&GetTempFileNameW(temp_directory,L"wvr",0,temp_name),"Temp config failed");
            struct TempConfig{std::filesystem::path path;~TempConfig(){std::error_code error;std::filesystem::remove(path,error);}}temp_config{temp_name};
            lunaris::modules::find("Freecam")->setEnabled(true);lunaris::modules::find("Freecam")->setKey('V');client_gui::freecam::speed=23.5f;esp_item_icon=false;esp_item_ammo=false;esp_icon_size=96;hud_sizes={0,1,2,3};screen_walk_on=false;screen_walk_only_gui=false;aim_predict=true;aim_predict_mode=0;aim_predict_ms=275;aim_priority=2;aim_multipoints=false;aim_draw_fov=true;aim_always=true;config_file=temp_config.path;weaver_lunaris::commit();save_config();float saved_fov=aim_fov,saved_smooth=aim_smooth;int saved_part=aim_part,saved_style=box_style;auto saved_keys=module_keys;
            client_gui::freecam::enabled=false;client_gui::freecam::speed=8;esp_item_icon=true;esp_item_ammo=true;esp_icon_size=36;hud_sizes.fill(1);screen_walk_on=true;screen_walk_only_gui=true;aim_predict=false;aim_predict_mode=1;aim_predict_ms=0;aim_priority=0;aim_multipoints=true;aim_draw_fov=false;aim_always=false;aim_fov=1;aim_smooth=1;aim_part=0;box_style=0;module_keys.fill(0);binding=0;set_theme(0);load_config();weaver_lunaris::initialize();require(std::abs(aim_fov-saved_fov)<.01f&&module_keys==saved_keys&&theme_index==1&&std::abs(aim_smooth-saved_smooth)<.01f&&aim_part==saved_part&&box_style==saved_style&&aim_draw_fov&&aim_always&&hud_sizes==std::array<int,4>{0,1,2,3}&&!screen_walk_on&&!screen_walk_only_gui&&aim_predict&&aim_predict_mode==0&&std::abs(aim_predict_ms-275)<.01f&&aim_priority==2&&!aim_multipoints&&!esp_item_icon&&!esp_item_ammo&&esp_icon_size==96&&client_gui::freecam::enabled&&client_gui::freecam::speed==23.5f&&module_keys[15]=='V',"Original per-module binds/config round-trip failed");// Check migration from the previous V4 common HUD size without losing key-list alignment.
            {std::ifstream input(temp_config.path);std::vector<std::string> lines;std::string line;while(std::getline(input,line))lines.push_back(line);require(lines.size()>=12,"Unexpected V9 layout");std::istringstream keys_line(lines[1]);std::string version;keys_line>>version;std::ostringstream old_keys;old_keys<<"LUNARIS_UI_V4";for(int i=0;i<13;++i){int value=0;keys_line>>value;old_keys<<' '<<value;}lines[1]=old_keys.str();{std::ofstream old(temp_config.path);for(unsigned i=0;i<7;++i)old<<lines[i]<<'\n';}hud_sizes.fill(3);load_config();require(hud_sizes==std::array<int,4>{hud_size,hud_size,hud_size,hud_size}&&!aim_predict&&screen_walk_on&&screen_walk_only_gui,"V4 HUD size/new setting migration failed");}
            {
                save_config();
                std::ifstream input(temp_config.path);std::vector<std::string> lines;std::string line;while(std::getline(input,line))lines.push_back(line);input.close();
                require(lines.size()>=12,"Unexpected V9 migration fixture");
                std::istringstream keys_line(lines[1]);std::string version;keys_line>>version;std::ostringstream old_keys;old_keys<<"LUNARIS_UI_V8";
                for(int i=0;i<15;++i){int value=0;keys_line>>value;old_keys<<' '<<value;}lines[1]=old_keys.str();
                {std::ofstream old(temp_config.path);for(unsigned i=0;i<11;++i)old<<lines[i]<<'\n';}
                client_gui::freecam::enabled=true;client_gui::freecam::speed=50;module_keys[15]='V';esp_item_icon=true;esp_item_ammo=true;esp_icon_size=36;
                load_config();require(!client_gui::freecam::enabled&&client_gui::freecam::speed==8&&module_keys[15]==0&&!esp_item_icon&&!esp_item_ammo&&esp_icon_size==96,"V8 key count or item ESP migration failed");
                weaver_lunaris::initialize();auto* flight=lunaris::modules::find("Freecam");require(flight!=nullptr&&!flight->enabled(),"Freecam adapter missing after migration");
                lunaris::FloatSetting* speed=nullptr;for(auto& setting:flight->settings())if(std::string(setting->name)=="Скорость")speed=dynamic_cast<lunaris::FloatSetting*>(setting.get());
                require(speed&&speed->min==1&&speed->max==50&&speed->ref==&client_gui::freecam::speed,"Freecam speed setting was not connected");
            }
            config_file.clear();
            std::array<double,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};auto direction=client_gui::world_direction(identity,10,0);require(std::abs(direction.x-10)<.001f&&std::abs(direction.z)<.001f,"Arrow direction regression");
            lunaris::ttf::at(regular,19);frame();require(std::abs(lunaris::ttf::at(regular,19)->FontSize-19)<.01f,"DirectWrite atlas rebuild failed");
            aim_draw_fov=false;aim_always=false;client_gui::display::Data sample;sample.status.valid=true;sample.status.temperature=18;sample.status.radiation=7;sample.status.comfort=42;client_gui::display::set_data(sample);settle();snap("status-active.bmp");sample.status.radiation=0;sample.status.comfort=0;client_gui::display::set_data(sample);settle();snap("status-inactive.bmp");
            arrow_size=12;arrow_radius=90;line_width=1.5f;esp_color[3]=1;SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(600,600));settle();box_style=0;snap("box-3d.bmp");box_style=1;snap("box-2d.bmp");if(!verify)require(screenshot(output.string().c_str()),"Menu screenshot failed");
            std::cout<<"PASS: original Cabin Italic/DirectWrite/icons, Lunaris panels/hover/animations/widgets, module SCM/Esc/cancel binds, wheel extension, 16 themes, ESP/Arrows/FOV/body/Smooth, SCM-only binds, theme-only ESP, independent HUD sizes, movement input forwarding/capture guards, V9 Freecam/item ESP/priority/multipoint persistence/V4 migration"<<std::endl;
        } else {
            ShowWindow(window,SW_SHOW);UpdateWindow(window);
            bool done=false;
            while(!done){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){if(message.message==WM_QUIT)done=true;TranslateMessage(&message);DispatchMessageW(&message);}if(done)break;frame();SwapBuffers(dc);Sleep(8);}
        }
    } catch(const std::exception& error){std::cerr<<error.what()<<std::endl;if(capture&&!verify&&argc>2)screenshot((std::filesystem::path(argv[2]).parent_path()/"failure.bmp").string().c_str());result=3;}
    client_gui::shutdown();wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);UnregisterClassW(wc.lpszClassName,wc.hInstance);
    return result;
}
