#include "client/modules/movement/freecam.hpp"
#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/color/themeUtil.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>
namespace client_gui::aim {
namespace {std::array<double,16> control_view{};}
namespace {std::atomic<double> debug_gain_x{.15},debug_gain_y{.15};}
namespace {std::atomic<unsigned> input_error{0};struct InputControl {double base=.15,fov_factor=1,gain_x=.15,gain_y=.15,yaw{},pitch{},last_yaw{},last_pitch{},sent_time{},step_time{},base_fov=90,projection_scale=1;unsigned response_frames{};long sent_x{},sent_y{};bool invert{},ready{},pending{};} control;double wrap(double a){return std::remainder(a,360.);}}
void configure_control(float sensitivity,float base_fov,bool invert,const std::array<double,16>& view,const std::array<double,16>& projection,bool valid){auto& c=control;if(!valid){c.ready=false;c.pending=false;input_error.store(ERROR_INVALID_DATA);return;}double fov=2*std::atan(1/std::max(projection[5],.001))*180/3.141592653589793;double ratio=std::clamp(fov/std::clamp((double)base_fov,30.,170.),.03,2.);double base=1.2*std::pow(std::clamp((double)sensitivity,0.,1.)*.6+.2,3);double yaw=std::atan2(view[8],view[0])*180/3.141592653589793,pitch=std::asin(std::clamp(-view[6],-1.,1.))*180/3.141592653589793;double now=GetTickCount64()*.001;
 if(!std::isfinite(sensitivity)||!std::isfinite(base_fov)||!std::isfinite(yaw)||!std::isfinite(pitch)||!std::all_of(view.begin(),view.end(),[](double v){return std::isfinite(v);})||!std::isfinite(projection[5])||projection[5]<=0){c.ready=false;c.pending=false;input_error.store(ERROR_INVALID_DATA);return;}
 if(!c.ready||std::abs(c.base-base)>1e-6||std::abs(c.fov_factor-ratio)>c.fov_factor*.04||c.invert!=invert){c.pending=false;c.step_time=0;}
 else if(c.pending){++c.response_frames;double dx=wrap(yaw-c.last_yaw),dy=pitch-c.last_pitch,elapsed=now-c.sent_time;if((elapsed>=.02&&c.response_frames>=2&&std::hypot(dx,dy)>.005)||elapsed>=.08)c.pending=false;}
 c.gain_x=c.gain_y=std::clamp(base*ratio,.0001,1.2);
 debug_gain_x.store(c.gain_x,std::memory_order_relaxed);debug_gain_y.store(c.gain_y,std::memory_order_relaxed);
 c.base=base;c.fov_factor=ratio;c.yaw=yaw;c.pitch=pitch;c.invert=invert;c.ready=true;c.base_fov=base_fov;c.projection_scale=projection[5];control_view=view;
}

void Controller::reset(){target_=0;point_=0;remainder_x_=0;remainder_y_=0;}
Motion Controller::step(const std::vector<Candidate>& candidates,float fov,float smooth,float dt,double gain_x,double gain_y,Priority priority) {
 if(!std::isfinite(fov)||!std::isfinite(smooth)||!std::isfinite(dt)||dt<=0){reset();return {};}
 const Candidate* best=nullptr;double best_score=std::numeric_limits<double>::max();
 constexpr double degrees=180.0/3.141592653589793;
 std::unordered_set<uintptr_t> primary_visible;
 for(const auto& candidate:candidates)if(candidate.point==0&&candidate.visible&&std::isfinite(candidate.x)&&std::isfinite(candidate.y)&&std::isfinite(candidate.z)&&candidate.z<-.001)primary_visible.insert(candidate.id);
 const bool has_primary=std::any_of(candidates.begin(),candidates.end(),[&](const Candidate& candidate){if(candidate.point||!candidate.visible||!candidate.id||!std::isfinite(candidate.x)||!std::isfinite(candidate.y)||!std::isfinite(candidate.z)||candidate.z>=-.001)return false;double distance=std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);return distance>.001&&std::acos(std::clamp(-candidate.z/distance,-1.,1.))*degrees<=std::clamp(double(fov),.001,179.9)*.5;});
 for(const auto& candidate:candidates) {
  if(candidate.point!=0&&(has_primary||primary_visible.count(candidate.id)))continue;
  if(!candidate.visible||!std::isfinite(candidate.x)||!std::isfinite(candidate.y)||!std::isfinite(candidate.z)||candidate.z>=-.001)continue;
  double distance=std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);
  if(distance<.001)continue;
  double angle=std::acos(std::clamp(-candidate.z/distance,-1.0,1.0))*degrees;
  if(angle>std::clamp(static_cast<double>(fov),.001,179.9)/2)continue;
  double yaw=std::atan2(candidate.x,-candidate.z)*degrees;
  double pitch=std::atan2(candidate.y,std::hypot(candidate.x,candidate.z))*degrees;
  double range=candidate.distance>0&&std::isfinite(candidate.distance)?candidate.distance:distance;
  double angular=angle/(std::clamp(static_cast<double>(fov),.001,179.9)*.5);
  double score=priority==Priority::Distance?range:priority==Priority::Balanced?.65*angular+.35*range/(range+30):angular;
  if(candidate.id==target_)score*=.94;
  if(candidate.id==target_&&candidate.point==point_)score*=.97;
  score+=std::hypot(yaw,pitch)*1e-8;
  if(score<best_score){best_score=score;best=&candidate;}
 }
 if(!best){reset();return {};}
 if(target_!=best->id||point_!=best->point){reset();target_=best->id;point_=best->point;}
 bool instant=smooth<=1.0001f;if(instant){remainder_x_=0;remainder_y_=0;}
 double alpha=1;
 double aim_x=best->x+best->lead_x,aim_y=best->y+best->lead_y,aim_z=best->z+best->lead_z;if(!std::isfinite(aim_x)||!std::isfinite(aim_y)||!std::isfinite(aim_z)||aim_z>=-.001){reset();return {};}
 double yaw=std::atan2(aim_x,-aim_z)*degrees;
 double pitch=std::atan2(aim_y,std::hypot(aim_x,aim_z))*degrees;
 double error=std::hypot(yaw,pitch);double speed=3000.0/std::clamp((double)smooth,2.,10.);if(!instant&&error>1e-8)alpha=std::min(1.,speed*std::clamp((double)dt,0.,.1)/error);if(!std::isfinite(gain_x)||!std::isfinite(gain_y)||std::abs(gain_x)<.00001||std::abs(gain_y)<.00001){reset();return {};}
 double yaw_step=std::clamp(yaw*alpha,-45.,45.),pitch_step=std::clamp(pitch*alpha,-20.,20.);
 double x=yaw_step/gain_x+remainder_x_;double y=-pitch_step/gain_y+remainder_y_;
 if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1000000||std::abs(y)>1000000){reset();return {};}
 Motion motion{static_cast<long>(std::lround(x)),static_cast<long>(std::lround(y)),best->id};
 remainder_x_=x-motion.dx;remainder_y_=y-motion.dy;return motion;
}
bool should_run(bool enabled,bool menu,bool foreground,bool held,bool hidden_cursor,bool always){return enabled&&!menu&&foreground&&(held||always)&&hidden_cursor;}
bool activation_held(bool aiming,bool firing,bool silent){return aiming||(silent&&firing);}
Motion bound_input(Motion motion,double base_gain){if(!std::isfinite(base_gain)||base_gain<.0001)return {};long x=static_cast<long>(std::floor(45/base_gain)),y=static_cast<long>(std::floor(20/base_gain));motion.dx=std::clamp(motion.dx,-x,x);motion.dy=std::clamp(motion.dy,-y,y);return motion;}
std::array<double,2> current_gain(){return {debug_gain_x.load(std::memory_order_relaxed),debug_gain_y.load(std::memory_order_relaxed)};}
void update(const std::vector<Candidate>& candidates,int axis,bool visibility_available) {
 using namespace client_gui::detail;
 static Controller controller;
 static silent::BurstTarget burst;
 static uint64_t burst_epoch{};
 if(control.ready){auto center=silent::solve({Candidate{1,0,0,-1,true}},control_view,axis,12);if(center){silent::camera_angles.store(silent::pack(center->angles),std::memory_order_relaxed);silent::camera_tick.store(GetTickCount64(),std::memory_order_release);}}
 CURSORINFO cursor{sizeof(CURSORINFO)};
 bool hidden=GetCursorInfo(&cursor)&&!(cursor.flags&CURSOR_SHOWING);
 bool firing=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
 bool held=activation_held((GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0,firing,silent::enabled.load());
 auto epoch=silent::reset_epoch.load();if(epoch!=burst_epoch){burst.reset();burst_epoch=epoch;}
 if(!silent::enabled.load()||!firing)burst.reset();
 if(freecam::active.load()||!should_run(aim_on,menu_open.load(),game_window&&GetForegroundWindow()==game_window,held,hidden,aim_always)){burst.reset();silent::clear(silent::ClearReason::Inactive);controller.reset();control.pending=false;control.step_time=0;return;}
 if(!control.ready){burst.reset();silent::clear(silent::ClearReason::NoControl);controller.reset();return;}
 if(silent::enabled){controller.reset();control.pending=false;control.step_time=0;
  double frame_budget=ImGui::GetIO().DeltaTime*3000.;
  unsigned lifetime=firing&&std::isfinite(frame_budget)?static_cast<unsigned>(std::clamp(frame_budget,80.,180.)):80;
  if(silent::state.load()==silent::State::Ready){
   if(!visibility_available&&firing&&burst.target()){
    // No new depth read is not evidence that the target became occluded.
    // Keep the lock and the existing bounded deadline; never extend stale aim.
    silent::clear_reason.store(silent::ClearReason::NoVisibilityData);silent::burst_target.store(burst.target());return;
   }
   auto solution=burst.step(candidates,control_view,axis,selection_fov(aim_fov,float(control.base_fov),float(control.projection_scale)),static_cast<Priority>(std::clamp(aim_priority,0,2)),firing);
   silent::publish(solution,lifetime);silent::burst_target.store(burst.target(),std::memory_order_relaxed);
  }else {burst.reset();silent::clear(silent::ClearReason::Backend);}
  return;
 }
 silent::clear();
 if(control.pending)return;double now=GetTickCount64()*.001;float step_dt=control.step_time?static_cast<float>(std::clamp(now-control.step_time,.001,.1)):ImGui::GetIO().DeltaTime;control.step_time=now;
 Motion motion=controller.step(candidates,selection_fov(aim_fov,float(control.base_fov),float(control.projection_scale)),aim_smooth,step_dt,control.gain_x,control.invert?-control.gain_y:control.gain_y,static_cast<Priority>(std::clamp(aim_priority,0,2)));
 motion=bound_input(motion,control.base);
 if(!motion.dx&&!motion.dy)return;
 INPUT input{};input.type=INPUT_MOUSE;input.mi.dx=motion.dx;input.mi.dy=motion.dy;input.mi.dwFlags=MOUSEEVENTF_MOVE;
 if(SendInput(1,&input,sizeof(input))!=1){unsigned error=GetLastError();input_error.store(error?error:1);controller.reset();}
 else {input_error.store(0);control.last_yaw=control.yaw;control.last_pitch=control.pitch;control.sent_x=motion.dx;control.sent_y=motion.dy;control.sent_time=GetTickCount64()*.001;control.response_frames=0;control.pending=true;}
}
float fov_radius(float fov,float vertical_scale,float height){if(!std::isfinite(fov)||!std::isfinite(vertical_scale)||!std::isfinite(height)||height<=0||vertical_scale<=0)return 0;return std::tan(std::clamp(fov,.001f,179.9f)*3.14159265358979323846f/360)*vertical_scale*height*.5f;}
float selection_fov(float configured,float base_fov,float projection_scale){if(!std::isfinite(configured)||!std::isfinite(base_fov)||!std::isfinite(projection_scale)||projection_scale<=0)return 0;constexpr double pi=3.14159265358979323846;double reference=1/std::tan(std::clamp(double(base_fov),30.,170.)*pi/360);return float(2*std::atan(std::tan(std::clamp(double(configured),.001,179.9)*pi/360)*reference/projection_scale)*180/pi);}
void draw_fov(const std::array<double,16>& projection,float base_fov){using namespace detail;if(!aim_on||!aim_draw_fov)return;auto display=ImGui::GetIO().DisplaySize;float effective=selection_fov(aim_fov,base_fov,float(projection[5]));float radius=fov_radius(effective,(float)projection[5],display.y);if(radius>0&&radius<100000)client_gui::draw_layer(client_gui::Layer::Fov)->AddCircle({display.x*.5f,display.y*.5f},radius,weaver::theme::p().accent.withAlpha(180.f/255.f).u32(),128,1.25f);}
unsigned last_error(){return input_error.load();}
}
