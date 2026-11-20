#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/combat/aimbot.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace client_gui::aim {
namespace {std::atomic<unsigned> input_error{0};struct InputControl {double base=.15,fov_factor=1,gain_x=.15,gain_y=.15,yaw{},pitch{},last_yaw{},last_pitch{},sent_time{},step_time{};unsigned response_frames{};long sent_x{},sent_y{};bool invert{},ready{},pending{};} control;double wrap(double a){return std::remainder(a,360.);}}
void configure_control(float sensitivity,float base_fov,bool invert,const std::array<double,16>& view,const std::array<double,16>& projection,bool valid){auto& c=control;if(!valid){c.ready=false;c.pending=false;input_error.store(ERROR_INVALID_DATA);return;}double fov=2*std::atan(1/std::max(projection[5],.001))*180/3.141592653589793;double ratio=std::clamp(fov/std::clamp((double)base_fov,30.,170.),.03,2.);double base=1.2*std::pow(std::clamp((double)sensitivity,0.,1.)*.6+.2,3);double yaw=std::atan2(view[8],view[0])*180/3.141592653589793,pitch=std::asin(std::clamp(-view[6],-1.,1.))*180/3.141592653589793;double now=GetTickCount64()*.001;
 if(!c.ready||std::abs(c.base-base)>1e-6||std::abs(c.fov_factor-ratio)>c.fov_factor*.04){c.gain_x=c.gain_y=base*ratio;c.pending=false;}
 else if(c.pending){++c.response_frames;double dx=wrap(yaw-c.last_yaw),dy=pitch-c.last_pitch;auto learn=[](long counts,double angle,double& gain){if(std::abs(counts)<2||std::abs(angle)<.0001)return;double observed=std::abs(angle/counts);if(observed>gain*.2&&observed<gain*5)gain=observed;};if(std::hypot(dx,dy)>.0001&&c.response_frames>=2){learn(c.sent_x,dx,c.gain_x);learn(c.sent_y,dy,c.gain_y);c.pending=false;}else if(now-c.sent_time>.08)c.pending=false;}
 c.base=base;c.fov_factor=ratio;c.yaw=yaw;c.pitch=pitch;c.invert=invert;c.ready=true;
}

void Controller::reset(){target_=0;remainder_x_=0;remainder_y_=0;}
Motion Controller::step(const std::vector<Candidate>& candidates,float fov,float smooth,float dt,double gain_x,double gain_y) {
 if(!std::isfinite(fov)||!std::isfinite(smooth)||!std::isfinite(dt)||dt<=0){reset();return {};}
 const Candidate* best=nullptr;double best_score=std::numeric_limits<double>::max();
 constexpr double degrees=180.0/3.141592653589793;
 for(const auto& candidate:candidates) {
  if(!candidate.visible||!std::isfinite(candidate.x)||!std::isfinite(candidate.y)||!std::isfinite(candidate.z)||candidate.z>=-.001)continue;
  double distance=std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);
  if(distance<.001)continue;
  double angle=std::acos(std::clamp(-candidate.z/distance,-1.0,1.0))*degrees;
  if(angle>std::clamp(static_cast<double>(fov),1.0,180.0)/2)continue;
  double yaw=std::atan2(candidate.x,-candidate.z)*degrees;
  double pitch=std::atan2(candidate.y,std::hypot(candidate.x,candidate.z))*degrees;
  if(smooth<=1.0001f&&candidate.id==target_){best=&candidate;break;}
  double score=yaw*yaw+pitch*pitch;
  if(score<best_score){best_score=score;best=&candidate;}
 }
 if(!best){reset();return {};}
 if(target_!=best->id){reset();target_=best->id;}
 bool instant=smooth<=1.0001f;if(instant){remainder_x_=0;remainder_y_=0;}
 double alpha=1;
 double aim_x=best->x+best->lead_x,aim_y=best->y+best->lead_y,aim_z=best->z+best->lead_z;if(!std::isfinite(aim_x)||!std::isfinite(aim_y)||!std::isfinite(aim_z)||aim_z>=-.001){reset();return {};}
 double yaw=std::atan2(best->x,-best->z)*degrees;
 double pitch=std::atan2(aim_y,std::hypot(aim_x,aim_z))*degrees;
 double error=std::hypot(yaw,pitch);double speed=3000.0/std::clamp((double)smooth,2.,10.);if(!instant&&error>1e-8)alpha=std::min(1.,speed*std::clamp((double)dt,0.,.1)/error);if(!std::isfinite(gain_x)||!std::isfinite(gain_y)||std::abs(gain_x)<.00001||std::abs(gain_y)<.00001){reset();return {};}
 double x=yaw/gain_x*alpha+remainder_x_;double y=-pitch/gain_y*alpha+remainder_y_;
 Motion motion{static_cast<long>(std::lround(x)),static_cast<long>(std::lround(y)),best->id};
 remainder_x_=x-motion.dx;remainder_y_=y-motion.dy;return motion;
}
bool should_run(bool enabled,bool menu,bool foreground,bool held,bool hidden_cursor,bool always){return enabled&&!menu&&foreground&&(held||always)&&hidden_cursor;}
void update(const std::vector<Candidate>& candidates) {
 using namespace client_gui::detail;
 static Controller controller;
 CURSORINFO cursor{sizeof(CURSORINFO)};
 bool hidden=GetCursorInfo(&cursor)&&!(cursor.flags&CURSOR_SHOWING);
 if(!should_run(aim_on,menu_open.load(),game_window&&GetForegroundWindow()==game_window,(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0,hidden,aim_always)){controller.reset();control.pending=false;control.step_time=0;return;}
 if(!control.ready){controller.reset();return;}
 if(control.pending)return;double now=GetTickCount64()*.001;float step_dt=control.step_time?static_cast<float>(std::clamp(now-control.step_time,.001,.1)):ImGui::GetIO().DeltaTime;control.step_time=now;
 Motion motion=controller.step(candidates,aim_fov,aim_smooth,step_dt,control.gain_x,control.invert?-control.gain_y:control.gain_y);
 if(!motion.dx&&!motion.dy)return;
 INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=motion.dx;input.mi.dy=motion.dy;input.mi.dwFlags=MOUSEEVENTF_MOVE;
 if(SendInput(1,&input,sizeof(input))!=1){unsigned error=GetLastError();input_error.store(error?error:1);controller.reset();}
 else {input_error.store(0);control.last_yaw=control.yaw;control.last_pitch=control.pitch;control.sent_x=motion.dx;control.sent_y=motion.dy;control.sent_time=GetTickCount64()*.001;control.response_frames=0;control.pending=true;}
}
float fov_radius(float fov,float vertical_scale,float height){if(!std::isfinite(fov)||!std::isfinite(vertical_scale)||!std::isfinite(height)||height<=0||vertical_scale<=0)return 0;return std::tan(std::clamp(fov,1.f,179.9f)*3.14159265358979323846f/360)*vertical_scale*height*.5f;}
void draw_fov(const std::array<double,16>& projection){using namespace detail;if(!aim_on||!aim_draw_fov)return;auto display=ImGui::GetIO().DisplaySize;float radius=fov_radius(aim_fov,(float)projection[5],display.y);if(radius>0&&radius<100000)client_gui::draw_layer(client_gui::Layer::Fov)->AddCircle({display.x*.5f,display.y*.5f},radius,(blue&0xffffffu)|(180u<<24),128,1.25f);}
unsigned last_error(){return input_error.load();}
}
