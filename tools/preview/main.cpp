#include "client/modules/combat/friends.hpp"
#include "client/ui/Menu/skeet_native.hpp"
#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/ui/Menu/umbrella/island_blur.hpp"
#include "client/modules/combat/friends.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/modules/visuals/weaver_particle_physics.hpp"
#include "client/client.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/aspect.hpp"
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
#include "client/ui/Menu/weaverAdapter.hpp"
#include "client/render/ttf_font.hpp"
#include "client/render/responsive.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/combat/multipoint.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include <sstream>
#include "client/modules/movement/freecam.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "util/color/themeUtil.hpp"
#include "backends/imgui_impl_opengl3.h"

namespace client_gui::detail { bool load_fonts(ImGuiIO&, float); }

int verify_aim_quality() {
    auto require=[](bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);};
    try {
        using namespace client_gui::aim;
        const float radius=fov_radius(selection_fov(12,90,1),1,1080);
        for(float zoom:{1.f,2.f,10.f,40.f}) {
            const float cone=selection_fov(12,90,zoom);
            require(std::abs(fov_radius(cone,zoom,1080)-radius)<.01f,"Zoom changed the aim circle radius");
            const double inside=std::tan(cone*.45*3.141592653589793/180)*100;
            const double outside=std::tan(cone*.55*3.141592653589793/180)*100;
            Controller included,excluded;
            require(included.step({{1,inside,0,-100,true}},cone,1,1.f/60).target==1,"Zoom excluded a point inside the circle");
            require(excluded.step({{1,outside,0,-100,true}},cone,1,1.f/60).target==0,"Zoom selected a point outside the circle");
        }
        for(auto priority:{Priority::Distance,Priority::Crosshair,Priority::Balanced}) {
            Controller controller;
            Candidate primary{900,1,0,-10,true,0,0,0,10,0},edge{900,-.1,0,-10,true,0,0,0,10,1};
            require(controller.step({edge,primary},90,1,1.f/60,.15,.15,priority).dx>0,"Multipoint replaced visible primary");
            primary.visible=false;require(controller.step({primary,edge},90,1,1.f/60,.15,.15,priority).dx<0,"Visible edge was ignored");
            edge.visible=false;require(controller.step({primary,edge},90,1,1.f/60).target==0,"Occluded target selected");
        }
        std::vector<Candidate> choices{{10,.1,0,-100,true,0,0,0,100,0},{20,3,0,-5,true,0,0,0,5,0}};
        Controller distance,crosshair;
        require(distance.step(choices,90,3,1.f/60,.15,.15,Priority::Distance).target==20,"Distance priority failed");
        require(crosshair.step(choices,90,3,1.f/60,.15,.15,Priority::Crosshair).target==10,"Crosshair priority failed");
        Controller predicted;
        Controller fallback_priority;
        require(fallback_priority.step({{3,.01,0,-5,true,0,0,0,5,1},{4,1,0,-20,true,0,0,0,20,0}},90,1,1.f/60,.15,.15,Priority::Crosshair).target==4,"Multipoint overrode another visible primary zone");
        require(predicted.step({{1,.1,0,-10,true,2,0,0}},10,1,1.f/60).dx>70,"Horizontal prediction was lost");
        auto bound=bound_input({1000000,-1000000,1},.15);
        require(bound.dx==300&&bound.dy==-133,"Input bounds failed");
        require(points(.6,1.8,.6,0,true).size()==15&&points(.6,1.8,.6,0,false).size()==1,"Multipoint geometry failed");
        require(probes(.6,1.8,.6,0,true,false).size()==15&&probes(.6,1.8,.6,0,false,true).size()==1,"Silent fallback altered ordinary or disabled multipoints");
        auto fallback_probes=probes(.6,1.8,.6,0,true,true);
        require(fallback_probes.size()==17&&fallback_probes.front().local.index==0&&fallback_probes[15].part==1&&fallback_probes[16].part==2&&fallback_probes[15].local.index>=100,"Silent backup zones or primary ordering failed");
        std::array<double,16> projection{1,0,0,0,0,1,0,0,0,0,-1.002,-1,0,0,-.2002,0};
        Point point{0,0,-10};std::array<int,4> viewport{0,0,512,512};auto pixel=project_point(projection,point,viewport);
        require(pixel.valid&&depth_visible(projection,point,float(pixel.depth),viewport)&&!depth_visible(projection,point,.5f,viewport),"Depth occlusion test failed");
        namespace prediction=client_gui::prediction;
        prediction::Ballistics bullet{true,true,25,0,0,100};
        auto smart=prediction::calculate({0,0,100},{4,0,0},true,0,0,bullet);
        auto aged=prediction::calculate({0,0,100},{4,0,0},true,0,0,bullet,.05);
        require(smart.status==prediction::Status::Smart&&smart.offset.x>.99&&smart.offset.x<1.01&&aged.offset.x>smart.offset.x+.19,"one-way RTT or snapshot-age prediction failed");
        require(!should_run(true,true,true,true,true)&&!should_run(true,false,false,true,true)&&should_run(true,false,true,false,true,true),"Activation guards failed");
        require(activation_held(false,true,true)&&activation_held(true,false,true)&&!activation_held(false,true,false)&&!activation_held(false,false,true),"Silent held-fire activation or ordinary AimBot activation changed");
        std::cout<<"PASS: aim priorities, primary zones before multipoints, depth visibility, input bounds, interception, half RTT, snapshot age and activation guards (no input sent)"<<std::endl;
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<std::endl;return 3;}
}

int verify_font_quality() {
    ImGui::CreateContext();
    int result=0;
    try {
        GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
        for(float dpi:{1.f,1.25f,1.5f,2.f}) {
            auto& io=ImGui::GetIO();
            if(!client_gui::detail::load_fonts(io,dpi)||!client_gui::umbrella::verify_fonts())throw std::runtime_error("Font build or coverage failed");
            unsigned native=0;
            for(auto* font:io.Fonts->Fonts) {
                if(!weaver::ttf::faceName(font))continue;
                ++native;
                if(font->FontSize!=std::round(font->FontSize))throw std::runtime_error("Fractional raster font size");
                for(const auto& glyph:font->Glyphs)
                    if(glyph.Visible&&(glyph.X0!=std::round(glyph.X0)||glyph.Y0!=std::round(glyph.Y0)||glyph.AdvanceX!=std::round(glyph.AdvanceX)))throw std::runtime_error("Glyph escaped the pixel grid");
            }
            unsigned char* pixels=nullptr;int width=0,height=0;io.Fonts->GetTexDataAsAlpha8(&pixels,&width,&height);
            if(!pixels||width>maximum||height>maximum||native<20)throw std::runtime_error("Invalid font atlas or native font registration");
            auto* font=client_gui::detail::regular;
            for(ImWchar cp:{ImWchar('H'),ImWchar(0x0416)}) {
                auto* glyph=font->FindGlyphNoFallback(cp);
                if(!glyph||!glyph->Visible)throw std::runtime_error("Latin or Cyrillic coverage missing");
                int solid=0,edges=0;
                for(int y=int(std::round(glyph->V0*height));y<int(std::round(glyph->V1*height));++y)
                    for(int x=int(std::round(glyph->U0*width));x<int(std::round(glyph->U1*width));++x){auto alpha=pixels[size_t(y)*width+x];solid+=alpha>=240;edges+=alpha>0&&alpha<240;}
                if(!solid||!edges)throw std::runtime_error("Font raster lost solid strokes or grayscale edges");
            }
            std::cout<<"PASS: DPI "<<dpi<<", "<<native<<" native fonts, atlas "<<width<<"x"<<height<<", pixel grid and Cyrillic coverage"<<std::endl;
        }
    }catch(const std::exception& error){std::cerr<<error.what()<<std::endl;result=3;}
    client_gui::umbrella::release();client_gui::skeet_native::release();
    ImGui::DestroyContext();weaver::ttf::release();
    return result;
}

int movement_down=0,movement_up=0;
LRESULT CALLBACK preview_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    if(wparam=='W'){if(message==WM_KEYDOWN)++movement_down;if(message==WM_KEYUP)++movement_up;}
    if (message == WM_CLOSE) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(window,message,wparam,lparam);
}

bool screenshot(const char* file) {
    GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);
    int width=viewport[2],height=viewport[3],stride=(width*3+3)&~3;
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
    if(argc>1&&std::string(argv[1])=="--aim-quality")return verify_aim_quality();
    bool verify_freecam=argc>1&&std::string(argv[1])=="--verify-freecam";
    bool verify=argc>1&&std::string(argv[1])=="--verify";
    bool responsive_check=argc>1&&std::string(argv[1])=="--responsive-check";
    bool skeet_capture=argc>1&&(std::string(argv[1])=="--skeet-capture"||std::string(argv[1])=="--capture");
    bool skin_capture=argc>1&&std::string(argv[1])=="--skin-preview-capture";
    bool umbrella_capture=verify||skin_capture||(argc>1&&std::string(argv[1])=="--umbrella-capture");
    bool capture=responsive_check||umbrella_capture||skeet_capture||verify||(argc>1&&std::string(argv[1])=="--capture");
    WNDCLASSW wc{};wc.style=CS_OWNDC;wc.lpfnWndProc=preview_proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"WeaverPreview";
    RegisterClassW(&wc);
    DWORD preview_style=responsive_check?WS_POPUP:WS_OVERLAPPEDWINDOW;
    RECT rect{0,0,1305,740};AdjustWindowRect(&rect,preview_style,FALSE);
    HWND window=CreateWindowW(wc.lpszClassName,L"weaver",preview_style,100,100,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,wc.hInstance,nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR format{};format.nSize=sizeof(format);format.nVersion=1;format.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;format.iPixelType=PFD_TYPE_RGBA;format.cColorBits=24;format.cDepthBits=24;
    int pixel_format=ChoosePixelFormat(dc,&format);
    if(!window||!pixel_format||!SetPixelFormat(dc,pixel_format,&format))return 1;
    HGLRC context=wglCreateContext(dc);
    if(!context||!wglMakeCurrent(dc,context))return 2;
    if(argc>1&&std::string(argv[1])=="--font-quality") {
        int result=verify_font_quality();
        wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);UnregisterClassW(wc.lpszClassName,wc.hInstance);
        return result;
    }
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
        if(responsive_check){
            namespace responsive=client_gui::responsive;
            require(responsive::scale_for({1920,1080},1)==.75f&&responsive::scale_for({2560,1440},1)==1.f,"QHD to Full HD scaling failed");
            for(auto size:{ImVec2{1280,720},ImVec2{1920,1080},ImVec2{2560,1440},ImVec2{3440,1440},ImVec2{3840,2160}})
                for(float dpi:{1.f,1.25f,1.5f,2.f})for(float manual:{1.f,1.25f,2.f}){
                    float base=responsive::scale_for(size,dpi),unit=responsive::menu_scale(size,base,manual,true),edge=responsive::margin(base);
                    require(1177*unit+2*edge<=size.x+.01f&&727*unit+2*edge<=size.y+.01f,"Menu exceeded viewport");
                    auto pos=responsive::clamp_position({5000,5000},{300*base,80*base},size);
                    require(pos.x+300*base<=size.x+1&&pos.y+80*base<=size.y+1,"Saved HUD position escaped viewport");
                }
            for(auto size:{ImVec2{1920,1080},ImVec2{1280,720},ImVec2{2560,1440},ImVec2{1920,1080}}){
                RECT resized{0,0,int(size.x),int(size.y)};AdjustWindowRect(&resized,preview_style,FALSE);
                require(SetWindowPos(window,nullptr,0,0,resized.right-resized.left,resized.bottom-resized.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)!=FALSE,"Preview resize failed");
                for(int percent:{100,200}){
                    client_gui::umbrella::debug_scale(percent);for(int i=0;i<16;++i)frame();
                    auto actual=ImGui::GetIO().DisplaySize;
                    require(actual.x==size.x&&actual.y==size.y,"Preview client size differs from requested resolution");
                    for(const char* name:{"menu:main","menu:settings","hud:watermark"}){
                        auto r=client_gui::umbrella::debug_bounds(name);
                        require(r.x>=0&&r.y>=0&&r.z>r.x&&r.w>r.y&&r.z<=actual.x+1&&r.w<=actual.y+1,"Rendered GUI escaped viewport after resize");
                    }
                    std::cout<<"PASS: "<<actual.x<<"x"<<actual.y<<", UI "<<client_gui::detail::loaded_dpi<<", menu "<<percent<<"%, windows and HUD fit"<<std::endl;
                    if(percent==100&&size.x==1920&&argc>2)require(screenshot(argv[2]),"Full HD capture failed");
                }
            }
        }else if(umbrella_capture){
            ImGui_ImplOpenGL3_Shutdown();
            require(!ImGui::GetIO().BackendRendererUserData,"Renderer backend did not detach");
            frame();
            require(ImGui::GetIO().BackendRendererUserData&&client_gui::ready(),"Missing renderer backend was not recovered");
            std::cout<<"PASS: missing OpenGL backend recovered before NewFrame"<<std::endl;
            require(client_gui::umbrella::verify_fonts(),"Umbrella font coverage missing");
            for(const auto& variant:client_gui::native_skins::variants)for(const auto& image:variant.images){
                require(client_gui::native_skins::image(image.source)!=nullptr,"SkinChanger base PNG resource missing");
                require(client_gui::native_skins::image(image.target)!=nullptr,"SkinChanger variant PNG resource missing");
            }
            std::cout<<"PASS: SkinChanger embedded base and variant PNG resources"<<std::endl;
            {client_gui::set_open(false);for(int i=0;i<12;++i)frame();
             glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);require(client_gui::begin_frame(dc,{},esp),"Font blending frame failed");
             auto* font=client_gui::umbrella::hud_font(18);client_gui::draw_layer(client_gui::Layer::Hud)->AddText(font,font->FontSize,{100,600},IM_COL32_WHITE,"HH ЖЖ Smooth");
             glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.95f);glEnable(GL_COLOR_LOGIC_OP);glLogicOp(GL_XOR);
             client_gui::end_frame();require(glIsEnabled(GL_ALPHA_TEST)&&glIsEnabled(GL_COLOR_LOGIC_OP),"Host text-rendering state was not restored");
             glDisable(GL_ALPHA_TEST);glDisable(GL_COLOR_LOGIC_OP);
             std::vector<unsigned char> pixels(180*40*3);glReadBuffer(GL_BACK);glReadPixels(95,100,180,40,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
             unsigned edges=0;for(size_t i=0;i<pixels.size();i+=3)if(pixels[i]>0&&pixels[i]<255&&pixels[i]==pixels[i+1]&&pixels[i]==pixels[i+2])++edges;
             require(edges>20,"Host alpha-test/logic state destroyed grayscale text antialiasing");
             std::cout<<"PASS: smooth grayscale text survives host alpha-test and XOR; host state restored"<<std::endl;}
            {namespace sk=client_gui::native_skins;auto old_selected=sk::selected;int old_weapon=sk::weapon;
             client_gui::set_open(true);client_gui::umbrella::debug_select("SkinChanger");for(int i=0;i<14;++i)frame();
             unsigned checked=0;
             for(size_t wi=0;wi<sk::catalog.size();++wi)for(size_t vi=0;vi<sk::catalog[wi].variants.size();++vi){
              sk::weapon=int(wi);sk::selected[wi]=int(vi);frame();
              require(client_gui::skeet_native::item_preview_ready(),"Selected skin has no decoded/uploaded GUI preview");++checked;}
             std::copy(old_selected.begin(),old_selected.end(),sk::selected.begin());sk::weapon=old_weapon;
             std::cout<<"PASS: all "<<checked<<" selectable skin previews decoded and uploaded in GUI"<<std::endl;}
            {namespace sk=client_gui::native_skins;
             bool old_enabled=sk::enabled;auto old_selected=sk::selected;auto variant=sk::variants.front();
             for(size_t i=0;i<sk::catalog.size();++i)if(sk::catalog[i].name==std::string(variant.weapon))for(size_t j=0;j<sk::catalog[i].variants.size();++j)if(sk::catalog[i].variants[j]==std::string(variant.name))sk::selected[i]=int(j);
             std::vector<GLuint> sources;std::vector<std::vector<unsigned char>> originals;
             for(const auto& pair:variant.images){auto source=sk::image(pair.source);require(source!=nullptr,"Missing signature fixture");
              GLuint id=0;glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
              glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,source->width,source->height,0,GL_RGBA,GL_UNSIGNED_BYTE,source->pixels.data());sources.push_back(id);originals.push_back(source->pixels);}
             sk::enabled=true;bool matched=false;
             for(unsigned attempt=0;attempt<256&&!matched;++attempt){sk::begin({variant.weapon,{}},true);matched=sk::ready.load();sk::end();}
             require(matched&&sk::signature_matches.load()==variant.images.size(),"Skin texture signatures did not resolve without JVM model offsets");
             for(size_t i=0;i<sources.size();++i){glBindTexture(GL_TEXTURE_2D,sources[i]);auto pixels=originals[i];glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());require(pixels==originals[i],"Skin source texture was not restored");}
             const auto uploads=sk::uploads.load(),restores=sk::restores.load();
             sk::direct_remap.store(true);
             for(unsigned frame=0;frame<5;++frame){
              sk::begin({variant.weapon,sources},true);require(sk::ready.load(),"Direct skin remap not ready");
              for(auto source:sources)require(sk::remap(GL_TEXTURE_2D,source)!=source,"Direct skin remap lost replacement");
              sk::end();
             }
             require(sk::uploads.load()==uploads&&sk::restores.load()==restores,"Direct skin remap still uploads/restores textures per frame");
             for(size_t i=0;i<sources.size();++i){glBindTexture(GL_TEXTURE_2D,sources[i]);auto pixels=originals[i];glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());require(pixels==originals[i],"Direct remap modified source texture");}
             sk::direct_remap.store(false);
             sk::shutdown();glDeleteTextures(GLsizei(sources.size()),sources.data());sk::enabled=old_enabled;std::copy(old_selected.begin(),old_selected.end(),sk::selected.begin());
             std::cout<<"PASS: texture signatures locate exact skin materials and restore originals without JVM model offsets"<<std::endl;}
            {using client_gui::particles::weaver::Particle;Particle p;p.position=p.previous={1,2,3};p.velocity={.21,.07,-.21};p.tick();
             require(std::abs(p.position.x-1.21)<1e-9&&std::abs(p.velocity.x-.21*.98f)<1e-9,"weaver tick drag mismatch");
             require(std::abs(p.position.y-(2+.07-.04*.0014f))<1e-9,"weaver gravity ordering mismatch");
             auto middle=p.interpolated(.5);require(std::abs(middle.x-1.105)<1e-9,"weaver interpolation mismatch");
             require(p.alpha()>0&&p.alpha()<1,"weaver fade-in mismatch");for(int i=0;i<60;++i)p.tick();require(p.dead,"weaver lifetime mismatch");}

            {namespace pt=client_gui::particles;bool oldOn=pt::enabled,oldIdle=pt::on_idle,oldWalk=pt::on_walk,oldPlayers=pt::on_players;
             require(pt::textures_ready(),"Original weaver.tech particle textures failed to load");
             require(pt::depth_visible(.3f,.5f)&&!pt::depth_visible(.7f,.5f)&&!pt::depth_visible(2.f,1.f),"Particle depth occlusion mismatch");
             pt::enabled=pt::on_idle=true;pt::on_walk=pt::on_players=false;
             internal_client::Frame scene{};scene.world=1;scene.camera_valid=true;
             scene.camera_matrix={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};scene.projection_matrix={1,0,0,0,0,1,0,0,0,0,-1.002,-1,0,0,-.2002,0};
             for(int i=0;i<55;++i){frame();pt::step(scene,0);}
             require(pt::alive.load()>0,"World particle emitter did not spawn");scene.world=2;frame();pt::step(scene,0);require(pt::alive.load()==0,"World change retained old particles");
             pt::clear();pt::enabled=oldOn;pt::on_idle=oldIdle;pt::on_walk=oldWalk;pt::on_players=oldPlayers;
            }
            {client_gui::set_open(false);client_gui::display::set_chat_open(true);frame();frame();
             auto before=client_gui::umbrella::debug_bounds("hud:watermark");require(before.z>before.x,"Watermark bounds unavailable");
             int x=int(before.x+20),y=int(before.y+15);
             SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(x,y));frame();
             SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));frame();
             SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+80,y+70));frame();frame();
             SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(x+80,y+70));frame();
             auto after=client_gui::umbrella::debug_bounds("hud:watermark");
             require(std::abs(after.x-before.x-80)<2&&std::abs(after.y-before.y-70)<2,"HUD drag with chat open failed");
             std::ostringstream savedPositions;client_gui::display::save_positions(savedPositions);
             std::istringstream resetPositions("10 10 -1 -1 10 130 600 420");require(client_gui::display::load_positions(resetPositions),"HUD defaults load failed");frame();
             std::istringstream restored(savedPositions.str());require(client_gui::display::load_positions(restored),"HUD position restore failed");frame();
             auto reloaded=client_gui::umbrella::debug_bounds("hud:watermark");require(std::abs(reloaded.x-after.x)<1&&std::abs(reloaded.y-after.y)<1,"Saved HUD position changed");
             std::istringstream invalidPositions("123 456 nan 1 2 3 4 5");require(!client_gui::display::load_positions(invalidPositions),"Invalid HUD position accepted");

             client_gui::display::set_chat_open(false);client_gui::set_open(true);for(int i=0;i<14;++i)frame();
            }
            client_gui::set_open(false);for(int i=0;i<12;++i)frame();
            require(client_gui::umbrella::debug_visibility()<.001f,"Menu did not finish closing");
            client_gui::set_open(true);frame();float first=client_gui::umbrella::debug_visibility();
            require(first>0&&first<1,"Menu opening transition missing");
            frame();require(client_gui::umbrella::debug_visibility()>first,"Opening animation did not advance");
            client_gui::set_open(false);frame();require(client_gui::umbrella::debug_visibility()>0,"Reversing animation snapped shut");
            for(int i=0;i<12;++i)frame();client_gui::set_open(true);for(int i=0;i<14;++i)frame();
            require(client_gui::umbrella::debug_visibility()>.999f,"Menu did not finish opening");
            { // Verify actual scene averaging, bounded coverage and GL state restoration.
             client_gui::set_open(false);for(int i=0;i<12;++i)frame();
             bool keys=client_gui::detail::keybinds_on;client_gui::detail::keybinds_on=false;
             glViewport(0,0,1305,740);glClearColor(.1f,.1f,.1f,1);glClear(GL_COLOR_BUFFER_BIT);
             glEnable(GL_SCISSOR_TEST);glScissor(200,0,1105,740);glClearColor(1,1,1,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
             require(client_gui::begin_frame(dc,{},esp),"Blur verification frame failed");
             client_gui::island_blur::panel(ImGui::GetForegroundDrawList(),ImVec2(100,450),ImVec2(300,550),8,3.5f);
             GLint textureBefore=0,readBefore=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&textureBefore);glGetIntegerv(GL_READ_BUFFER,&readBefore);
             client_gui::end_frame();require(client_gui::island_blur::ready(),"Island blur shader did not complete");GLint textureAfter=0,readAfter=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&textureAfter);glGetIntegerv(GL_READ_BUFFER,&readAfter);
             require(textureBefore==textureAfter&&readBefore==readAfter,"Blur leaked OpenGL state");
             unsigned char inside[3]{},outside[3]{};glReadBuffer(GL_BACK);glReadPixels(198,740-500,1,1,GL_RGB,GL_UNSIGNED_BYTE,inside);glReadPixels(198,740-400,1,1,GL_RGB,GL_UNSIGNED_BYTE,outside);
             require(inside[0]>45&&inside[0]<220,"Scene blur did not mix the contrast boundary");
             require(outside[0]<35,"Blur affected pixels outside its panel");
             client_gui::detail::keybinds_on=keys;client_gui::set_open(true);for(int i=0;i<14;++i)frame();
            }

            {
             client_gui::set_open(false);for(int i=0;i<12;++i)frame();
             auto transitionWidth=[&](float amount,bool island=false) {
              glViewport(0,0,1305,740);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
              require(client_gui::begin_frame(dc,{},esp),"Composite blur frame failed");
              client_gui::draw_layer(client_gui::Layer::Esp)->AddRectFilled({200,0},{1305,740},IM_COL32_WHITE);
              if(island)client_gui::island_blur::panel(client_gui::draw_layer(client_gui::Layer::Hud),{100,200},{300,600},0,amount);
              else client_gui::island_blur::background(ImGui::GetBackgroundDrawList(),amount);
              client_gui::end_frame();
              unsigned char pixels[160*3]{};glReadBuffer(GL_BACK);glReadPixels(120,340,160,1,GL_RGB,GL_UNSIGNED_BYTE,pixels);
              int transition=0;for(int i=0;i<160;++i)transition+=pixels[i*3]>25&&pixels[i*3]<230;
              return transition;
             };
             int off=transitionWidth(0),weak=transitionWidth(3.5f),strong=transitionWidth(22),hud=transitionWidth(22,true);
             require(off<=1&&weak>=4&&strong>weak*2&&hud>weak*2,"Blur strength or custom-layer capture failed");
             std::cout<<"PASS: composite blur transition widths "<<off<<", "<<weak<<", "<<strong<<", HUD "<<hud<<" pixels"<<std::endl;
             {
              using namespace client_gui::detail;
              auto previousFile=config_file;int previousPriority=aim_priority;bool previousMultipoints=aim_multipoints,previousSilent=client_gui::aim::silent::enabled;float previousBlur=menu_blur;
              auto* armor=weaver::modules::find("AutoArmor");require(armor,"AutoArmor was not registered");
              auto previousArmor=client_gui::autoarmor::enabled,previousInstant=client_gui::fastloot::instant;int previousBurst=client_gui::fastshoot::burst;
              armor->setEnabled(true);client_gui::fastloot::instant=true;client_gui::fastshoot::burst=5;
              auto testFile=std::filesystem::temp_directory_path()/("weaver-aim-config-"+std::to_string(GetCurrentProcessId())+".cfg");config_file=testFile;
              aim_priority=2;aim_multipoints=false;menu_blur=.83f;client_gui::aim::silent::enabled=true;save_config();
              aim_priority=0;aim_multipoints=true;menu_blur=0;client_gui::aim::silent::enabled=false;load_config();
              require(aim_priority==2&&!aim_multipoints&&std::abs(menu_blur-.83f)<.001f&&client_gui::aim::silent::enabled,"Aim, Silent or blur configuration did not persist");
              client_gui::autoarmor::enabled=false;client_gui::fastloot::instant=false;client_gui::fastshoot::burst=1;load_config();
              require(client_gui::autoarmor::enabled&&client_gui::fastloot::instant&&client_gui::fastshoot::burst==5,"AutoArmor, instant loot or burst configuration did not persist");
              client_gui::aim::silent::set_enabled(false);save_config();
              client_gui::aim::silent::set_enabled(true);load_config();
              require(!client_gui::aim::silent::enabled,"Disabled Silent configuration did not persist");
              aim_priority=previousPriority;aim_multipoints=previousMultipoints;menu_blur=previousBlur;client_gui::aim::silent::enabled=previousSilent;config_file=previousFile;
              client_gui::autoarmor::enabled=previousArmor;client_gui::fastloot::instant=previousInstant;client_gui::fastshoot::burst=previousBurst;
              std::error_code cleanupError;std::filesystem::remove(testFile,cleanupError);
              std::cout<<"PASS: aim priority, multipoint and blur config round trip"<<std::endl;
             }
             client_gui::set_open(true);for(int i=0;i<14;++i)frame();
            }

            for(auto* module:weaver::modules::all()){client_gui::umbrella::debug_select(module->name());frame();}
             {
              auto previousFile=client_gui::detail::config_file;
              auto toggleFile=std::filesystem::temp_directory_path()/("weaver-silent-toggle-"+std::to_string(GetCurrentProcessId())+".cfg");
              client_gui::detail::config_file=toggleFile;
              auto savedSilent=[&](bool on){std::ifstream file(toggleFile);std::string line;while(std::getline(file,line))if(line==std::string("WEAVER_SILENT_V1 ")+(on?"1":"0"))return true;return false;};
              bool previousSilent=client_gui::aim::silent::enabled.load();client_gui::aim::silent::set_enabled(false);
              client_gui::umbrella::debug_select("AimBot");frame();
              auto toggle=client_gui::umbrella::debug_bounds("aim:silent");require(toggle.z>toggle.x&&toggle.w>toggle.y,"Umbrella AimBot Silent toggle missing");
              click(int((toggle.x+toggle.z)*.5f),int((toggle.y+toggle.w)*.5f));require(client_gui::aim::silent::enabled.load(),"Umbrella Silent toggle did not enable");
              require(savedSilent(true),"Umbrella Silent enable was not automatically saved");
              frame();toggle=client_gui::umbrella::debug_bounds("aim:silent");
              click(int((toggle.x+toggle.z)*.5f),int((toggle.y+toggle.w)*.5f));require(!client_gui::aim::silent::enabled.load(),"Umbrella Silent toggle did not disable");
              require(savedSilent(false),"Umbrella Silent disable was not automatically saved");
              client_gui::aim::silent::set_enabled(previousSilent);
              client_gui::detail::config_file=previousFile;std::error_code cleanup;std::filesystem::remove(toggleFile,cleanup);
             }
            {
             float previous=client_gui::detail::menu_blur;
             auto slider=client_gui::umbrella::debug_bounds("settings:blur-slider");int cy=int((slider.y+slider.w)*.5f);
             click(int(slider.x+(slider.z-slider.x)*.9f),cy);require(client_gui::detail::menu_blur>.8f,"Blur slider did not increase radius");
             click(int(slider.x+(slider.z-slider.x)*.08f),cy);require(client_gui::detail::menu_blur<.2f,"Blur slider did not decrease radius");
             client_gui::detail::menu_blur=previous;frame();
             std::cout<<"PASS: actual GUI blur slider controls radius"<<std::endl;
            }
            if(skin_capture){auto bounds=client_gui::umbrella::debug_bounds("menu:settings");float unit=(bounds.z-bounds.x)/323.f;click(int(bounds.x+312*unit),int(bounds.y+14.5f*unit));client_gui::umbrella::debug_scale(200);client_gui::native_skins::weapon=0;client_gui::native_skins::selected[0]=4;}
            client_gui::umbrella::debug_select(skin_capture?"SkinChanger":"PlayerESP");for(int i=0;i<8;++i)frame();
            if(!verify)require(screenshot(argc>2?argv[2]:"umbrella-menu.bmp"),"Umbrella capture failed");
            std::cout<<"PASS: Umbrella fonts and module rendering"<<std::endl;
        }else if(skeet_capture){
            auto output=std::filesystem::path(argc>2?argv[2]:"skeet-menu.bmp");
            for(int tab=0;tab<(int)weaver::Category::Count;++tab){
                client_gui::skeet_native::select_category(tab);
                auto list=weaver::modules::inCategory((weaver::Category)tab);
                for(int i=0;i<(int)list.size();++i){client_gui::skeet_native::select_module(tab,i);frame();}

            }
            client_gui::skeet_native::select_module(0,0);
            client_gui::skeet_native::select_category(0);
            for(int i=0;i<3;++i)frame();
            float r[4]{};
            auto locate=[&](const char* name,int scope){require(client_gui::skeet_native::control_bounds(name,scope,r),"Native control not found");};
            auto* aim=weaver::modules::find("AimBot");bool was=aim->enabled();locate("AimBot",0);click((int)(r[0]+25),(int)(r[1]+6));require(aim->enabled()!=was,"Native checkbox failed");click((int)(r[0]+25),(int)(r[1]+6));require(aim->enabled()==was,"Native checkbox restore failed");
            locate("FOV",1);float oldFov=client_gui::detail::aim_fov;click((int)(r[0]+r[2]*.7f),(int)(r[1]+24));require(client_gui::detail::aim_fov!=oldFov,"Native slider failed");client_gui::detail::aim_fov=oldFov;frame();
            locate("Место наводки",1);int oldPart=client_gui::detail::aim_part;click((int)(r[0]+40),(int)(r[1]+28));click((int)(r[0]+40),(int)(r[1]+47+18*(oldPart==0?1:0)+7));require(client_gui::detail::aim_part!=oldPart,"Native combobox failed");client_gui::detail::aim_part=oldPart;frame();
            int oldKey=aim->key();auto keyLabel=oldKey?std::string("[")+weaver::binds::keyName(oldKey)+"]":std::string("[-]");locate(keyLabel.c_str(),1);click((int)(r[0]+r[2]/2),(int)(r[1]+6));require(weaver::binds::captureTarget()==aim,"Native bind button failed");SendMessageW(window,WM_KEYDOWN,'K',0);frame();SendMessageW(window,WM_KEYUP,'K',0);frame();require(aim->key()=='K',"Native bind capture failed");aim->setKey(oldKey);
            locate("Movement",2);click((int)(r[0]+30),(int)(r[1]+30));frame();locate("FreeCum",0);
            float leftCard[4]{},rightCard[4]{};
            require(client_gui::skeet_native::control_bounds("AutoSprint",5,leftCard)&&client_gui::skeet_native::control_bounds("FreeCum",5,rightCard),"Movement cards missing");
            require(leftCard[1]==rightCard[1]&&leftCard[3]==rightCard[3],"Paired cards have uneven top/bottom edges");
            if(!verify)require(screenshot((output.parent_path()/"skeet-movement-aligned.bmp").string().c_str()),"Movement screenshot failed");
            client_gui::skeet_native::select_category(6);client_gui::skeet_native::select_module(6,0);frame();frame();
            locate("##nickname",1);click((int)(r[0]+30),(int)(r[1]+8));
            const char* friendName="NativeGuiTest";for(const char* c=friendName;*c;++c){SendMessageW(window,WM_CHAR,*c,0);frame();}
            locate("Add friend",1);click((int)(r[0]+50),(int)(r[1]+7));frame();require(client_gui::friends::contains(friendName),"Native textbox/add friend failed");
            locate("Remove: NativeGuiTest",1);click((int)(r[0]+50),(int)(r[1]+7));frame();require(!client_gui::friends::contains(friendName),"Native remove friend failed");
            client_gui::skeet_native::select_category(5);client_gui::skeet_native::select_module(5,0);frame();frame();locate("Theme",1);
            int previousTheme=weaver::theme::current(),nextTheme=previousTheme==0?1:0;click((int)(r[0]+40),(int)(r[1]+28));click((int)(r[0]+40),(int)(r[1]+47+18*nextTheme+7));
            require(weaver::theme::current()==nextTheme&&client_gui::detail::theme_index==nextTheme,"Theme selector did not apply/persist selection");
            if(!verify)require(screenshot((output.parent_path()/"skeet-themes.bmp").string().c_str()),"Themes screenshot failed");client_gui::detail::set_theme(previousTheme);frame();
            require(client_gui::skeet_native::cards_fit_content(),"Card height/clipping/overlap regression");
            client_gui::skeet_native::select_category(3);frame();frame();locate("",3);float rootX=r[0],rootY=r[1],rootW=r[2];locate("PlayerESP",5);float originalY=r[1];
            int wheelX=(int)(rootX+rootW-80),wheelY=(int)(rootY+120);SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(wheelX,wheelY));frame();
            for(int i=0;i<6;++i){SendMessageW(window,WM_MOUSEWHEEL,MAKEWPARAM(0,(WORD)(short)-120),0);frame();}
            locate("PlayerESP",5);require(r[1]<originalY,"Whole card area did not scroll");require(client_gui::skeet_native::cards_fit_content(),"Scrolling enabled inner card bars");
            if(!verify)require(screenshot((output.parent_path()/"skeet-visuals-scrolled.bmp").string().c_str()),"Visuals screenshot failed");
            client_gui::skeet_native::select_category(0);frame();locate("",3);float startX=r[0],startY=r[1];int dragX=(int)(r[0]+r[2]-16),dragY=(int)(r[1]+16);
            SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(dragX,dragY));frame();SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(dragX,dragY));frame();SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(dragX+24,dragY+18));frame();SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(dragX+24,dragY+18));frame();locate("",3);require(r[0]==startX+24&&r[1]==startY+18,"Native menu drag failed");
            if(!verify)require(screenshot(output.string().c_str()),"Skeet screenshot failed");
            std::cout<<"PASS: Native Skeet categories/settings, checkbox, slider, combobox, keybind capture, tab selection, native friend textbox/add/remove, content-sized cards, shared scrolling and window drag"<<std::endl;
        } else if(verify_freecam){
            using namespace client_gui::detail;
            auto* camera=weaver::modules::find("FreeCum");
            // module_count is the number of persisted key slots; removed modules may leave gaps.
            require(camera,"FreeCum registration failed");
            camera->setEnabled(true);require(client_gui::freecam::enabled&&camera->enabled(),"FreeCum enable failed");
            camera->setEnabled(false);require(!client_gui::freecam::enabled,"FreeCum disable failed");
            wchar_t dir[MAX_PATH]{},name[MAX_PATH]{};
            require(GetTempPathW(MAX_PATH,dir)&&GetTempFileNameW(dir,L"cam",0,name),"Temp config failed");
            struct Cleanup{std::filesystem::path path;~Cleanup(){std::error_code e;std::filesystem::remove(path,e);}} cleanup{name};
            config_file=name;esp_corners=true;camera->setKey('V');client_gui::freecam::speed=17.5f;
            auto* timer=weaver::modules::find("Timer");auto* loot=weaver::modules::find("FastLoot");
            require(timer&&loot,"Timer/FastLoot registration failed");
            timer->setKey('G');timer->setEnabled(true);client_gui::timer::multiplier=1.14f;
            loot->setKey('B');loot->setEnabled(true);client_gui::fastloot::rate=37;
            client_gui::fastloot::all_slots=false;client_gui::fastloot::activation=1;client_gui::fastloot::hold_shift=false;
            aim_predict=false;aim_predict_mode=1;aim_predict_ms=87;
            client_gui::ambience::enabled=true;client_gui::ambience::preset=2;client_gui::ambience::brightness=.7f;client_gui::ambience::rotation=45;client_gui::fov::enabled=true;client_gui::fov::degrees=110;client_gui::movement_assist::auto_sprint=true;
            client_gui::saturation::enabled=true;client_gui::saturation::strength=.6f;client_gui::aspect::enabled=true;client_gui::aspect::ratio=1.6f;
            const char* extra_names[]{"Ambience","AutoSprint","Saturation","AspectRatio"};
            for(int i=0;i<4;++i){auto* extra=weaver::modules::find(extra_names[i]);require(extra!=nullptr,"Assist/visual module registration failed");extra->setKey('J'+i);}
            client_gui::friends::names.clear();require(client_gui::friends::add("Teammate"),"Friend add failed");require(!client_gui::friends::add("TEAMMATE")&&client_gui::friends::contains("teammate"),"Friend matching failed");
            weaver_ui::commit();save_config();
            camera->setKey(0);module_keys[15]=0;client_gui::freecam::speed=1;client_gui::freecam::enabled=true;
            timer->setKey(0);loot->setKey(0);module_keys[19]=0;module_keys[18]=0;
            client_gui::timer::multiplier=1;client_gui::fastloot::rate=2;client_gui::fastloot::all_slots=true;
            client_gui::fastloot::activation=0;client_gui::fastloot::hold_shift=true;loot->setEnabled(false);
            client_gui::movement_assist::auto_sprint=false;client_gui::ambience::enabled=false;client_gui::ambience::preset=0;client_gui::fov::enabled=false;client_gui::fov::degrees=70;
            client_gui::saturation::enabled=false;client_gui::saturation::strength=1;client_gui::aspect::enabled=false;client_gui::aspect::ratio=1.3333f;
            for(int i=0;i<4;++i)module_keys[20+i]=0;
            client_gui::friends::names.clear();
            esp_corners=false;load_config();weaver_ui::initialize();
            require(!aim_predict&&aim_predict_mode==1&&aim_predict_ms==87,"Prediction V2 preferences were overwritten by migration");
            require(esp_corners,"Corners config persistence failed");
            require(client_gui::friends::contains("TEAMMATE"),"Friend persistence failed");
            require(camera->key()=='V'&&std::abs(client_gui::freecam::speed-17.5f)<.001&&!camera->enabled(),"FreeCum persistence/startup reset failed");
            require(weaver::modules::find("Spider")==nullptr&&client_gui::movement_assist::auto_sprint,"Removed module or AutoSprint persistence failed");
            require(client_gui::ambience::enabled&&client_gui::ambience::preset==2&&std::abs(client_gui::ambience::brightness-.7f)<.001&&client_gui::ambience::rotation==45,"Ambience persistence failed");
            require(client_gui::fov::enabled&&client_gui::fov::degrees==110,"FovChanger persistence failed");
            require(client_gui::saturation::enabled&&std::abs(client_gui::saturation::strength-.6f)<.001&&client_gui::aspect::enabled&&std::abs(client_gui::aspect::ratio-1.6f)<.001,"Saturation/AspectRatio persistence failed");
            for(int i=0;i<4;++i)require(weaver::modules::find(extra_names[i])->key()=='J'+i,"Assist/visual key alignment failed");
            require(timer->key()=='G'&&!timer->enabled()&&std::abs(client_gui::timer::multiplier-1.14f)<.001,"Timer persistence/startup reset failed");
            require(loot->key()=='B'&&loot->enabled()&&client_gui::fastloot::rate==37&&!client_gui::fastloot::all_slots&&client_gui::fastloot::activation==1&&!client_gui::fastloot::hold_shift,"FastLoot V2 persistence/key alignment failed");
            {std::ifstream input(config_file);std::vector<std::string> lines;std::string line;while(std::getline(input,line))if(line.find("WEAVER_FREECAM_V1")!=0)lines.push_back(line);
             std::ofstream old(config_file);for(auto& value:lines)old<<value<<'\n';}
            load_config();require(module_keys[0]==binding.load(),"V6 key alignment changed");
            config_file.clear();
            std::cout<<"PASS: FreeCum/Timer registration, speed/bind persistence, disabled startup, FastLoot V2 settings/key alignment, V6 compatibility"<<std::endl;
        } else {
            ShowWindow(window,SW_SHOW);UpdateWindow(window);
            bool done=false;
            while(!done){MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){if(message.message==WM_QUIT)done=true;TranslateMessage(&message);DispatchMessageW(&message);}if(done)break;frame();SwapBuffers(dc);Sleep(8);}
        }
    } catch(const std::exception& error){std::cerr<<error.what()<<std::endl;if(capture&&!verify&&argc>2)screenshot((std::filesystem::path(argv[2]).parent_path()/"failure.bmp").string().c_str());result=3;}
    client_gui::shutdown();wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);UnregisterClassW(wc.lpszClassName,wc.hInstance);
    return result;
}
