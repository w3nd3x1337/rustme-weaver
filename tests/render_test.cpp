#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/hooks/hooks.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/visuals/zoom.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/combat/prediction.hpp"
#include "client/modules/combat/multipoint.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/modules/movement/freecam.hpp"
#include "client/game/latency.hpp"
#include "client/modules/visuals/fullbright.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "util/color/themeUtil.hpp"
#include "imgui.h"
#include <gl/GL.h>
#include <stdexcept>
#include <iostream>
#include <cmath>
#include <algorithm>
#include <limits>
using namespace internal_client;

void verify_item_esp();
int main() {
 HWND window=CreateWindowExW(0,L"STATIC",L"weaver renderer test",WS_POPUP,0,0,512,512,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(!window)return 1;
 HDC dc=GetDC(window);PIXELFORMATDESCRIPTOR format{};format.nSize=sizeof(format);format.nVersion=1;format.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;format.iPixelType=PFD_TYPE_RGBA;format.cColorBits=24;format.cDepthBits=24;
 int index=ChoosePixelFormat(dc,&format);if(!index||!SetPixelFormat(dc,index,&format))return 2;
 HGLRC context=wglCreateContext(dc);if(!context||!wglMakeCurrent(dc,context))return 3;
 int result=0;
 auto require=[](bool condition,const char* error){if(!condition)throw std::runtime_error(error);};
 try {
  verify_item_esp();
  glViewport(0,0,512,512);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glMatrixMode(GL_PROJECTION);glLoadIdentity();glFrustum(-1,1,-1,1,1,100);
  std::array<double,16> projection{};glGetDoublev(GL_PROJECTION_MATRIX,projection.data());
  std::array<double,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
  glMatrixMode(GL_MODELVIEW);glLoadIdentity();glTranslated(2,0,-5);
  auto frame=std::make_shared<Frame>();frame->entities.push_back({0x10000,{1.7,0,-5.3},{2.3,1.8,-4.7}});
  std::atomic_store(&latest_frame,std::shared_ptr<const Frame>(frame));
  observe_translation(2,0,-5);require(pending_count()==1,"Render transform capture failed");observe_translation(2,0,-5);require(pending_count()==1,"Duplicate entity capture");
  glMatrixMode(GL_MODELVIEW);glLoadIdentity();glMatrixMode(GL_PROJECTION);glLoadIdentity();glViewport(3,4,100,90);glEnable(GL_SCISSOR_TEST);glScissor(0,0,1,1);glColorMask(GL_TRUE,GL_FALSE,GL_FALSE,GL_FALSE);
  require(render_pending()==1,"3D box render failed");int vertices3d=ImGui::GetDrawData()->TotalVtxCount;
  std::array<int,4> viewport{};glGetIntegerv(GL_VIEWPORT,viewport.data());require(viewport==std::array<int,4>{3,4,100,90}&&glIsEnabled(GL_SCISSOR_TEST),"Viewport/scissor leaked");
  GLint mode{};glGetIntegerv(GL_MATRIX_MODE,&mode);require(mode==GL_PROJECTION,"Matrix mode leaked");
  std::array<double,16> matrix{};for(GLenum kind:{GL_MODELVIEW_MATRIX,GL_PROJECTION_MATRIX}){glGetDoublev(kind,matrix.data());require(matrix==identity,"Matrix state leaked");}
  std::array<GLboolean,4> mask{};glGetBooleanv(GL_COLOR_WRITEMASK,mask.data());require(mask==std::array<GLboolean,4>{GL_TRUE,GL_FALSE,GL_FALSE,GL_FALSE},"Color mask leaked");
  auto colored_pixels=[&](){std::vector<unsigned char> pixels(512*512*3);glReadBuffer(GL_BACK);glReadPixels(0,0,512,512,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());auto color=lunaris::theme::p().accent;int expected[]{int(color.r*255),int(color.g*255),int(color.b*255)};unsigned count=0;for(int y=220;y<380;++y)for(int x=320;x<410;++x){size_t p=(y*512+x)*3;if(std::abs(pixels[p]-expected[0])<25&&std::abs(pixels[p+1]-expected[1])<25&&std::abs(pixels[p+2]-expected[2])<25)++count;}return count;};
  require(colored_pixels()>10,"No pixels in current theme color");
  client_gui::detail::box_style=1;client_gui::detail::set_theme(0);client_gui::detail::esp_color[0]=0;client_gui::detail::esp_color[1]=1;client_gui::detail::esp_color[2]=0;
  require(render_pending()==1,"2D box render failed");require(colored_pixels()>10,"Box color did not follow theme");require(ImGui::GetDrawData()->TotalVtxCount<vertices3d,"2D mode still renders 3D edges");
  auto hidden=std::make_shared<Frame>();hidden->camera_valid=true;hidden->camera_matrix=identity;hidden->projection_matrix=projection;hidden->viewport={0,0,512,512};hidden->entities.push_back({0x20000,{1.7,0,-5.3},{2.3,1.8,-4.7},"Visible"});hidden->entities.push_back({0x30000,{-1.3,0,-6.3},{-.7,1.8,-5.7},"Behind wall"});preferred_axis.store(0);
  std::atomic_store(&latest_frame,std::shared_ptr<const Frame>(hidden));require(render_pending()==2,"Players without model callbacks were lost");
  drawing_enabled.store(false);require(render_pending()==0,"Disabled ESP still renders boxes");drawing_enabled.store(true);
  require(client_gui::begin_frame(dc,{},drawing_enabled),"Frame init failed");
  auto model=identity;model[12]=2;model[14]=-5;
  client_gui::detail::esp_lines=false;client_gui::detail::esp_tags=false;int before=client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size;client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6,"Nickname");require(client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size==before,"Disabled tag still draws");
  client_gui::detail::esp_item_icon=false;client_gui::detail::esp_item_ammo=true;
  client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6,"","unknown_item",0);
  require(client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size>before,"Empty magazine badge missing without name or icon");
  before=client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size;
  client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6,"","unknown_item",-1);
  require(client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size==before,"Unknown ammo drew a badge");
  client_gui::detail::esp_item_ammo=false;
  client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6,"","unknown_item",30);
  require(client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size==before,"Disabled ammo still draws");
  client_gui::detail::esp_item_icon=true;client_gui::detail::esp_item_ammo=true;
  client_gui::detail::esp_tags=true;client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6,"Nickname");require(client_gui::draw_layer(client_gui::Layer::Esp)->VtxBuffer.Size>before,"Lunaris nameplate missing");
  client_gui::detail::esp_lines=true;model[12]=0;model[14]=5;require(!client_gui::draw_box(model,projection,{0,0,512,512},.6,1.8,.6),"Entity behind camera was drawn");model[14]=-1;require(client_gui::draw_box(model,projection,{0,0,512,512},.6,.6,1),"Near-plane crossing was lost");
  client_gui::end_frame();
  for(int list=0;list<ImGui::GetDrawData()->CmdListsCount;++list)for(const auto& vertex:ImGui::GetDrawData()->CmdLists[list]->VtxBuffer)require(std::isfinite(vertex.pos.x)&&std::isfinite(vertex.pos.y),"Nonfinite clipped vertex");
  using namespace client_gui::aim;
  {
    for(auto priority:{Priority::Distance,Priority::Crosshair,Priority::Balanced}){
      Controller fallback;
      Candidate primary{900,1,0,-10,true,0,0,0,10,0},edge{900,-.1,0,-10,true,0,0,0,10,1};
      require(fallback.step({edge,primary},90,1,1.f/60,.15,.15,priority).dx>0,"Multipoint replaced visible primary");
      primary.visible=false;require(fallback.step({primary,edge},90,1,1.f/60,.15,.15,priority).dx<0,"Blocked primary did not allow multipoint");
      primary.visible=true;require(fallback.step({edge,primary},90,1,1.f/60,.15,.15,priority).dx>0,"Aim did not return from multipoint to primary");
      primary.x=100;require(fallback.step({edge,primary},20,1,1.f/60,.15,.15,priority).target==0,"Visible primary outside FOV incorrectly enabled multipoints");
      primary.visible=false;edge.visible=false;require(fallback.step({primary,edge},90,1,1.f/60).target==0,"Fully blocked target was selected");
    }
  }
  require(should_run(true,false,true,true,true),"Aim activation gate failed");require(!should_run(false,false,true,true,true)&&!should_run(true,true,true,true,true)&&!should_run(true,false,false,true,true)&&!should_run(true,false,true,false,true)&&!should_run(true,false,true,true,false),"Aim activation guards failed");
  require(should_run(true,false,true,false,true,true),"Always aim did not allow released RMB");require(!should_run(true,true,true,false,true,true)&&!should_run(true,false,false,false,true,true)&&!should_run(true,false,true,false,false,true),"Always aim bypassed UI/focus/cursor guards");
  Controller instant;auto snap_motion=instant.step({{8,std::tan(40*3.141592653589793/180)*10,0,-10,true}},100,1,1.f/60);require(snap_motion.target==8&&std::abs(snap_motion.dx*.15-40)<.08&&snap_motion.dx>64,"Smooth=1 retained speed cap or smoothing");require(instant.step({{9,.01,0,-10,true},{8,1,0,-10,true}},100,1,1.f/60).target==9,"Crosshair priority retained a worse target");require(std::abs(fov_radius(90,1,512)-256)<.01,"FOV radius does not match angular target cone");
  Controller controller;auto motion=controller.step({{1,1,1,-10,true}},60,8,1.0f/60);require(motion.target==1&&motion.dx>0&&motion.dy<0,"Aim direction failed");
  require(controller.step({{1,1,1,-10,false}},60,8,1.0f/60).target==0,"Unobserved target was selected");require(controller.step({{1,0,0,10,true}},60,8,1.0f/60).target==0,"Target behind camera was selected");require(controller.step({{1,10,0,-10,true}},10,8,1.0f/60).target==0,"FOV selection failed");
  require(controller.step({{1,1,0,-10,true},{2,.1,0,-10,true}},60,8,1.0f/60).target==2,"Nearest-angle target selection failed");
  Controller fast,slow;require(std::abs(fast.step({{1,1,0,-10,true}},60,1,1.0f/60).dx)>std::abs(slow.step({{1,1,0,-10,true}},60,30,1.0f/60).dx),"Smooth does not affect speed");
  auto simulate=[](int fps){Controller c;double angle=10;for(int i=0;i<fps;++i){auto step=c.step({{1,std::tan(angle*3.141592653589793/180)*10,0,-10,true}},60,8,1.0f/fps);angle-=step.dx*.15;}return angle;};require(std::abs(simulate(60)-simulate(120))<.3,"Aim smoothing depends on FPS");
  using namespace client_gui::detail;
  zoom_on=true;zoom_smoothing=0;zoom_strength=4;client_gui::zoom::next_frame();auto zoomed=projection;client_gui::zoom::projection(zoomed.data());require(std::abs(zoomed[0]/projection[0]-4)<.01,"Zoom projection strength failed");require(zoomed[10]==projection[10]&&zoomed[11]==projection[11]&&zoomed[14]==projection[14],"Zoom altered depth projection");auto ortho_matrix=identity;client_gui::zoom::projection(ortho_matrix.data());require(ortho_matrix==identity,"Zoom altered HUD projection");zoom_on=false;client_gui::zoom::reset();
  require(client_gui::begin_frame(dc,{},drawing_enabled),"Tracer frame failed");arrow_mode=1;auto count=client_gui::draw_arrows({{1,0,400,100,true},{1,0,0,0,false}});require(count==2,"Tracer lost offscreen target");ImVec2 endpoint;require(client_gui::tracer_endpoint({0,1}, {512,512},endpoint)&&std::abs(endpoint.x-256)<.01&&std::abs(endpoint.y-504)<.01,"Behind-camera Tracer should point to bottom edge");require(!client_gui::tracer_endpoint({0,0},{512,512},endpoint),"Zero-length tracer should be rejected");arrow_mode=0;require(client_gui::draw_arrows({{1,0}})==1&&client_gui::arrow_texture_ready(),"User triangle PNG did not upload");aim_on=true;aim_draw_fov=true;int fov_before=client_gui::draw_layer(client_gui::Layer::Fov)->VtxBuffer.Size;client_gui::aim::draw_fov(projection);require(client_gui::draw_layer(client_gui::Layer::Fov)->VtxBuffer.Size>fov_before,"FOV circle not drawn");aim_draw_fov=false;fov_before=client_gui::draw_layer(client_gui::Layer::Fov)->VtxBuffer.Size;client_gui::aim::draw_fov(projection);require(client_gui::draw_layer(client_gui::Layer::Fov)->VtxBuffer.Size==fov_before,"Disabled FOV circle still draws");aim_on=false;client_gui::end_frame();
  client_gui::display::Status status;status.valid=true;status.temperature=18;require(client_gui::display::active_status(status,0,40).empty(),"Inactive Status values were shown");status.radiation=5;status.comfort=20;auto active_status=client_gui::display::active_status(status,0,40);require(active_status.size()==2&&active_status[0].value=="5"&&active_status[1].value=="20%","Status active values incorrect");status.valid=false;require(client_gui::display::active_status(status,0,40).empty(),"Invalid Status values were shown");
  glViewport(0,0,512,512);glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glDepthMask(GL_TRUE);glMatrixMode(GL_PROJECTION);glLoadMatrixd(projection.data());glMatrixMode(GL_MODELVIEW);glLoadIdentity();
  client_gui::hands::enabled=true;
  float hand_offset=0;glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.5f);
  auto hand_pass=[&](){client_gui::hands::end_frame();glClearColor(.06f,.08f,.1f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);client_gui::hands::capture();glClear(GL_DEPTH_BUFFER_BIT);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glColor3f(.6f,.4f,.2f);glBegin(GL_QUADS);glVertex3f(-.5f+hand_offset,-.5f,-2);glVertex3f(.5f+hand_offset,-.5f,-2);glVertex3f(.5f+hand_offset,.5f,-2);glVertex3f(-.5f+hand_offset,.5f,-2);glEnd();client_gui::hands::composite();require(client_gui::hands::error().empty(),client_gui::hands::error().c_str());};
  hand_pass();require(client_gui::hands::passes()>0,"Hands first-person pass did not compose");unsigned char pixel[3]{};glReadBuffer(GL_BACK);glReadPixels(256,256,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);require(pixel[0]>100,"Hands lost original hand color");
  require(glIsEnabled(GL_ALPHA_TEST),"Hands leaked alpha-test state");client_gui::hands::trail=false;hand_offset=1.2f;hand_pass();glReadPixels(256,256,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);require(pixel[0]<30&&pixel[1]<35,"Hands retained old position under game alpha test");hand_offset=0;
  client_gui::hands::hide_original=true;client_gui::hands::outline=false;client_gui::hands::glow=false;client_gui::hands::trail=false;hand_pass();glReadPixels(256,256,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel);require(pixel[0]<30&&pixel[1]<35,"Hands hide-original did not restore scene");
  for(int mode=1;mode<=3;++mode){client_gui::hands::fill=mode;hand_pass();}client_gui::hands::trail=true;client_gui::hands::trail_mode=1;hand_pass();client_gui::hands::enabled=false;client_gui::hands::end_frame();
  install_hooks();no_render=true;cancel_hurt=true;glMatrixMode(GL_MODELVIEW);glLoadIdentity();glRotatef(-35,0,1,0);glRotatef(-9,0,0,1);glRotatef(35,0,1,0);glGetDoublev(GL_MODELVIEW_MATRIX,matrix.data());for(unsigned i=0;i<16;++i)require(std::abs(matrix[i]-identity[i])<1e-6,"NoRender failed to cancel hurt camera");
  no_render=false;glLoadIdentity();glRotatef(-35,0,1,0);glRotatef(-9,0,0,1);glRotatef(35,0,1,0);glGetDoublev(GL_MODELVIEW_MATRIX,matrix.data());require(std::abs(matrix[0]-1)>1e-4,"Disabled NoRender removed camera rotation");
  no_render=true;glLoadIdentity();glRotatef(-35,0,1,0);glRotatef(-9,0,0,1);glTranslatef(1,0,0);glRotatef(35,0,1,0);glGetDoublev(GL_MODELVIEW_MATRIX,matrix.data());require(std::abs(matrix[12])>.1,"NoRender removed unrelated model transforms");no_render=false;remove_hooks();
  Controller base_rate,ads_rate,instant_gain;std::vector<Candidate> fixed_target{{77,std::tan(40*3.141592653589793/180)*10,0,-10,true}};auto base_step=base_rate.step(fixed_target,100,2,1.f/60,.15,.15),ads_step=ads_rate.step(fixed_target,100,2,1.f/60,.03,.03);require(std::abs(base_step.dx*.15-ads_step.dx*.03)<.16,"Angular aim speed changed with scoped mouse gain");require(std::abs(instant_gain.step(fixed_target,100,1,1.f/60,.02,.02).dx*.02-40)<.02,"Instant aim ignored actual mouse gain");
  namespace pred=client_gui::prediction;pred::Ballistics bullet{true,true,25,0,0,100};auto manual=pred::calculate({0,0,100},{4,0,0},true,1,.25,{});require(std::abs(manual.offset.x-1)<1e-8,"Normal prediction slider failed");require(pred::calculate({0,0,100},{},true,1,.5,{}).offset.x==0,"Stationary target should have no lead");auto smart=pred::calculate({0,0,100},{4,0,0},true,0,0,bullet);require(smart.status==pred::Status::Smart&&smart.flight_seconds>.199&&smart.flight_seconds<.202&&smart.offset.x>.99&&smart.offset.x<1.01,"Smart prediction did not combine flight and half RTT");bullet.ping_ms=200;auto delayed=pred::calculate({0,0,100},{4,0,0},true,0,0,bullet);require(delayed.offset.x>smart.offset.x,"Ping did not increase lead");bullet.friction=.02;require(pred::calculate({0,0,100},{4,0,0},true,0,0,bullet).flight_seconds>delayed.flight_seconds,"Projectile friction was ignored");bullet.valid=false;require(pred::calculate({0,0,100},{4,0,0},true,0,0,bullet).status==pred::Status::NoProfile,"Smart prediction fabricated missing profile");bullet.valid=true;bullet.ping_valid=false;require(pred::calculate({0,0,100},{4,0,0},true,0,0,bullet).status==pred::Status::NoPing,"Smart prediction fabricated ping");
  pred::Tracker tracker;tracker.observe(1,{0,0,0},1);auto velocity=tracker.observe(1,{.2,0,0},1.05);require(std::abs(velocity.x-4)<1e-6,"Target velocity estimate incorrect");tracker.observe(1,{.2,0,0},1.1);require(tracker.observe(1,{.2,0,0},1.3).x==0,"Stopped target retained stale velocity");require(tracker.observe(1,{500,0,0},1.35).x==0,"Teleport became huge prediction velocity");Controller predicted_aim;auto led=predicted_aim.step({{1,.1,0,-10,true,2,0,0}},10,1,1.f/60);require(led.target==1&&led.dx>70&&led.dx<90,"Prediction should lead beyond selection FOV without losing current target");
  require(latency::choose_endpoint({{1,443},{2,25565}})==2&&latency::choose_endpoint({{1,25565},{2,25565}})==0&&latency::choose_endpoint({{1,12345},{2,12346}})==0&&latency::choose_endpoint({{1,12345},{1,12346}})==1,"Latency endpoint selection is ambiguous");
  namespace walk=client_gui::screen_walk;require(walk::allowed({true,true,true,false,true,false,false}),"ScreenWalk blocked client GUI");require(!walk::allowed({true,true,false,true,true,false,false}),"Only GUI allowed containers");require(walk::allowed({true,false,false,true,true,false,false}),"ScreenWalk blocked container mode");require(!walk::allowed({true,false,false,false,true,false,false})&&!walk::allowed({true,false,true,true,false,false,false})&&!walk::allowed({true,false,true,true,true,true,false})&&!walk::allowed({true,false,true,true,true,false,true})&&!walk::allowed({false,false,true,true,true,false,false}),"ScreenWalk chat/focus/text/capture/disabled guards failed");require(walk::virtual_key(87)=='W'&&walk::virtual_key(340)==VK_LSHIFT&&walk::virtual_key(341)==VK_LCONTROL,"Movement key mapping incorrect");
  require(client_gui::begin_frame(dc,{},drawing_enabled),"Layer frame failed");for(auto layer:{client_gui::Layer::Esp,client_gui::Layer::Fov,client_gui::Layer::Arrows,client_gui::Layer::Hud})client_gui::draw_layer(layer)->AddRectFilled({2,2},{20,20},IM_COL32_WHITE);ImGui::Begin("Layer GUI");ImGui::TextUnformatted("top");ImGui::End();ImGui::GetForegroundDrawList()->AddRectFilled({22,22},{40,40},IM_COL32_WHITE);client_gui::end_frame();auto* data=ImGui::GetDrawData();for(int i=0;i<4;++i)require(data->CmdLists[i]==client_gui::draw_layer((client_gui::Layer)i),"Render layer order incorrect");require(data->CmdListsCount>4,"ClickGui/windows missing above overlay layers");
  install_hooks();
  using ActiveTexture=void(APIENTRY*)(GLenum);auto active=(ActiveTexture)wglGetProcAddress("glActiveTexture");require(active!=nullptr,"ActiveTexture unavailable");active(0x84C1);GLuint lightmap=0;glGenTextures(1,&lightmap);glBindTexture(GL_TEXTURE_2D,lightmap);std::vector<unsigned char> dark(16*16*4,24),lit(16*16*4);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,dark.data());fullbright_on=true;client_gui::fullbright::bind_texture(&glBindTexture,GL_TEXTURE_2D,lightmap);GLint white=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&white);require((GLuint)white!=lightmap&&fullbright_ready.load(),"FullBright did not replace lightmap");glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,lit.data());require(std::all_of(lit.begin(),lit.end(),[](auto v){return v==255;}),"FullBright texture is not full white");client_gui::fullbright::upload(&glTexSubImage2D,GL_TEXTURE_2D,0,0,0,16,16,GL_RGBA,GL_UNSIGNED_BYTE,dark.data());glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,lit.data());require(lit[0]==255,"Night lightmap update overwrote FullBright");fullbright_on=false;client_gui::fullbright::update();GLint restored=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&restored);require((GLuint)restored==lightmap,"FullBright did not restore lightmap binding");client_gui::fullbright::shutdown();glDeleteTextures(1,&lightmap);active(0x84C0);remove_hooks();
  {auto old_hud=hud,old_watermark=watermark_on,old_array=array_list;std::vector<int> keys;for(auto* m:lunaris::modules::all()){keys.push_back(m->key());m->setKey(0);}hud=false;watermark_on=false;array_list=false;client_gui::display::Data empty;empty.status.valid=true;empty.status.temperature=18;client_gui::display::set_data(empty);menu_open.store(false);require(client_gui::begin_frame(dc,{},drawing_enabled),"Empty HUD frame failed");require(client_gui::draw_layer(client_gui::Layer::Hud)->VtxBuffer.Size==0,"Empty HUD previews appeared outside chat");client_gui::display::set_chat_open(true);client_gui::display::draw();require(client_gui::draw_layer(client_gui::Layer::Hud)->VtxBuffer.Size>0,"Chat did not show empty HUD previews");require(client_gui::display::captures_mouse(15,135,true)&&client_gui::display::captures_mouse(15,135,false),"Chat HUD drag region missing");client_gui::end_frame();client_gui::display::set_chat_open(false);menu_open.store(true);require(client_gui::begin_frame(dc,{},drawing_enabled),"Menu HUD frame failed");require(client_gui::draw_layer(client_gui::Layer::Hud)->VtxBuffer.Size==0,"Empty HUD previews appeared in ClickGui");client_gui::end_frame();menu_open.store(false);hud=old_hud;watermark_on=old_watermark;array_list=old_array;unsigned i=0;for(auto* m:lunaris::modules::all())m->setKey(keys[i++]);}
  {void* allocation=nullptr;for(uintptr_t base:{0x61000000ull,0x62000000ull,0x63000000ull}){allocation=VirtualAlloc((void*)base,65536,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(allocation)break;}require(allocation!=nullptr,"Cannot allocate isolated object test arena");struct Arena{void* p;~Arena(){VirtualFree(p,0,MEM_RELEASE);}}arena{allocation};auto saved_session=session;Address base=(Address)allocation,holder=base+0x100,handle=base+0x200,mirror_object=base+0x300,profile=base+0x600,uuid=base+0xA00,bytes=base+0xB00;session={};session.pid=1;session.fire_holder=holder;session.fire_profile=base+0x500;session.string_class=base+0x900;auto put32=[](Address a,uint32_t v){memcpy((void*)a,&v,4);};auto put64=[](Address a,uint64_t v){memcpy((void*)a,&v,8);};put64(holder+0x70,handle);put64(handle,mirror_object);put64(mirror_object+16,holder);put32(mirror_object+116,(uint32_t)profile);put32(profile+8,(uint32_t)session.fire_profile);put32(uuid+8,(uint32_t)session.string_class);put32(uuid+20,(uint32_t)bytes);put32(bytes+12,8);memcpy((void*)(bytes+16),"weapon-1",8);put32(profile+136,(uint32_t)uuid);put64(profile+16,1);unsigned offsets[]{60,64,68,72,80,84};for(unsigned i=0;i<6;++i){float value=(float)i+1;memcpy((void*)(profile+offsets[i]),&value,4);}float bullet_speed=32.4f;memcpy((void*)(profile+88),&bullet_speed,4);no_recoil_on=true;update_game_effects();require(recoil_ready.load(),"NoRecoil did not patch active profile");for(auto offset:offsets)require(*(float*)(profile+offset)==0,"NoRecoil left a recoil modifier");require(*(float*)(profile+88)==bullet_speed,"NoRecoil changed ballistic speed");no_recoil_on=false;update_game_effects();for(unsigned i=0;i<6;++i)require(*(float*)(profile+offsets[i])==(float)i+1,"NoRecoil did not restore modifier");update_game_effects(true);session=saved_session;}
  {
    std::vector<Candidate> choices{{10,.1,0,-100,true,0,0,0,100},{20,2,0,-10,true,0,0,0,10},{30,2,0,-30,true,0,0,0,30}};
    Controller distance,crosshair,balanced;
    require(distance.step(choices,90,3,1.f/60,.15,.15,Priority::Distance).target==20,"Distance priority ignored range");
    require(crosshair.step(choices,90,3,1.f/60,.15,.15,Priority::Crosshair).target==10,"Crosshair priority ignored angle");
    require(balanced.step(choices,90,3,1.f/60,.15,.15,Priority::Balanced).target==30,"Balanced priority did not trade angle and range");
    Controller pitch_limit;auto limited=pitch_limit.step({{1,0,100,-1,true}},180,1,1.f/60,.0001,.0001);
    require(std::abs(limited.dy*.0001)<=20.001,"Pitch correction exceeded angular bound");
    auto raw=bound_input({1000000,-1000000,1},.15);
    require(std::abs(raw.dx*.15)<=45&&std::abs(raw.dy*.15)<=20,"Scope input exceeded unscoped angular bound");
    auto noisy=identity;for(int i=0;i<1000;++i){noisy[6]=std::sin(i*.37)*.02;configure_control(.5f,90,false,noisy,projection,true);}
    auto gain=current_gain();require(gain[0]>.04&&gain[0]<.4&&gain[0]==gain[1],"Camera noise collapsed mouse gain");
    auto stale=pred::calculate({0,0,100},{4,2,0},true,1,0,bullet,.03);
    bullet.ping_valid=true;bullet.ping_ms=100;
    auto compensated=pred::calculate({0,0,100},{4,2,0},true,1,0,bullet,.03);
    require(std::abs(compensated.offset.x-.32)<1e-6&&std::abs(compensated.offset.y-.16)<1e-6,"Delay did not use both axes, half RTT and snapshot age");
    glPushAttrib(GL_ALL_ATTRIB_BITS);glViewport(0,0,512,512);glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glClearDepth(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadMatrixd(projection.data());glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glBegin(GL_QUADS);glVertex3d(-.24,-.15,-5.808);glVertex3d(.24,-.15,-5.808);glVertex3d(.24,.15,-5.808);glVertex3d(-.24,.15,-5.808);glEnd();
    glBegin(GL_QUADS);glVertex3d(-3,-3,-3);glVertex3d(.02,-3,-3);glVertex3d(.02,3,-3);glVertex3d(-3,3,-3);glEnd();
    auto head=identity;head[13]=-1.8*.92;head[14]=-6;std::array<int,4> vp{0,0,512,512};unsigned exposed=0;bool center_visible=false;
    auto samples=points(.6,1.8,.6,0,true);require(samples.size()==15&&points(.6,1.8,.6,0,false).size()==1,"Multipoint toggle did not change samples");
    for(auto p:samples){auto front=front_surface(head,p,.6,1.8,.6,0);auto pixel=project_point(projection,front,vp);if(!pixel.valid)continue;float scene=1;glReadPixels((int)pixel.x,(int)pixel.y,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&scene);bool visible=depth_visible(projection,front,scene,vp);if(!p.index)center_visible=visible;if(visible)exposed++;}
    require(!center_visible&&exposed>0,"Multipoints did not find the exposed head edge behind a wall");
    require(!depth_visible(projection,{0,0,-6},1,vp),"Background pixel was treated as visible target");
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
  }
  {
    namespace fc=client_gui::freecam;
    auto simulate=[&](int fps,bool boost,double forward,double right,double up){fc::Controller c;auto v=identity;c.step(v,{0,0,0},1,0,true,true,0,0,0,false,8);for(int i=1;i<=fps;++i){v=identity;require(c.step(v,{0,0,0},1,double(i)/fps,true,true,forward,right,up,boost,8),"Freecam step failed");}return c.offset;};
    auto sixty=simulate(60,false,1,0,0),fast=simulate(120,false,1,0,0),diagonal=simulate(60,false,1,1,1),boost=simulate(60,true,1,0,0);
    require(std::abs(sixty[2]+8)<1e-8&&std::abs(sixty[2]-fast[2])<1e-8,"Freecam speed depends on FPS");
    require(std::abs(std::hypot(std::hypot(diagonal[0],diagonal[1]),diagonal[2])-8)<1e-8,"Freecam diagonal speed is not normalized");
    require(std::abs(boost[2]+24)<1e-8,"Freecam boost failed");
    fc::Controller c;auto v=identity;c.step(v,{10,20,30},1,1,true,true,0,0,0,false,8);v=identity;
    c.step(v,{11,22,33},1,1.1,true,false,1,1,1,false,8);
    require(c.offset==std::array<double,3>{0,0,0}&&v[12]==1&&v[13]==2&&v[14]==3,"Freecam anchor moved with player or ignored blocked input");
    v=identity;c.step(v,{0,0,0},2,10,true,true,1,0,0,false,8);require(c.offset==std::array<double,3>{0,0,0},"Freecam world transition jumped");
    v=identity;c.step(v,{0,0,0},2,20,true,true,1,0,0,false,8);require(std::abs(c.offset[2]+.8)<1e-8,"Freecam long frame was not clamped");
    v=identity;require(!c.step(v,{0,0,0},2,21,false,true,0,0,0,false,8)&&c.world==0,"Freecam disable did not reset");
    v=identity;v[0]=std::numeric_limits<double>::quiet_NaN();require(!c.step(v,{0,0,0},2,22,true,true,1,0,0,false,8),"Freecam accepted nonfinite matrix");
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    Frame camera;camera.world=9;camera.camera_valid=true;camera.origins={Vec3{10,20,30},Vec3{}};preferred_axis.store(0);fc::enabled=true;fc::speed=8;fc::reset();
    std::array<float,16> capture{};std::transform(identity.begin(),identity.end(),capture.begin(),[](double value){return static_cast<float>(value);});
    require(apply_freecam_view(capture.data(),camera,1,true,{0,0,0},false),"Freecam camera bridge failed");
    std::transform(identity.begin(),identity.end(),capture.begin(),[](double value){return static_cast<float>(value);});require(apply_freecam_view(capture.data(),camera,1.1,true,{1,0,0},false),"Freecam camera movement failed");
    std::array<double,16> actual{};glGetDoublev(GL_MODELVIEW_MATRIX,actual.data());require(std::abs(actual[14]-.8)<1e-6&&std::abs(capture[14]-.8f)<1e-6&&fc::active.load(),"Freecam scene and ESP camera diverged");
    auto captured_frame=std::make_shared<Frame>(camera);captured_frame->camera_view_buffer=reinterpret_cast<Address>(capture.data());captured_frame->sample_tick=GetTickCount64();
    std::atomic_store(&latest_frame,std::shared_ptr<const Frame>(captured_frame));install_hooks();
    glLoadIdentity();std::array<float,16> unrelated{};glGetFloatv(GL_MODELVIEW_MATRIX,unrelated.data());require(unrelated[14]==0,"Freecam changed an unrelated matrix query");
    glGetFloatv(GL_MODELVIEW_MATRIX,capture.data());glGetDoublev(GL_MODELVIEW_MATRIX,actual.data());require(std::abs(capture[14]-.8f)<1e-6&&std::abs(actual[14]-.8)<1e-6,"Freecam hook did not update both camera buffer and scene");
    captured_frame->sample_tick=GetTickCount64()-1000;glLoadIdentity();glGetFloatv(GL_MODELVIEW_MATRIX,capture.data());require(!fc::active.load()&&capture[14]==0,"Stale camera kept Freecam active");remove_hooks();
    fc::enabled=false;require(!apply_freecam_view(capture.data(),camera,1.2,true,{1,0,0},false)&&!fc::active.load()&&fc::controller.world==0,"Freecam camera remained active after disable");
    glPopMatrix();
  }
  require(glGetError()==GL_NO_ERROR,"OpenGL error");
  std::cout<<"PASS: 3D/2D/theme/outline, hidden-player world projection, nameplates, clipping, GL restore, Hands shaders/fills/depth mask, Zoom projection, Tracer clipping, NoRender cancellation/guards, Aim selection/FOV/Smooth/activation/FPS, prediction/velocity/latency/drag, two-axis half-RTT lead, priorities, exposed-edge multipoints, bounded input, gain-invariant rate, layer ordering, chat previews/drag, NoRecoil patch/restore, FullBright upload/restore, ScreenWalk scope/guards, Freecam FPS/diagonals/boost/anchor/world reset/camera hook (no system input sent)"<<std::endl;
 }catch(const std::exception& error){std::cerr<<error.what()<<std::endl;result=4;}
 remove_hooks();client_gui::shutdown();wglMakeCurrent(nullptr,nullptr);wglDeleteContext(context);ReleaseDC(window,dc);DestroyWindow(window);return result;
}
