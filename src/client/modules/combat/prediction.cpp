#include "client/modules/combat/prediction.hpp"
#include <cmath>
#include <algorithm>
#include <atomic>
#include <array>
namespace client_gui::prediction {
namespace {
std::atomic<Status> current{Status::Off};
std::atomic<double> debug_distance{},debug_flight{},debug_lead{},debug_network{},debug_drop{};
double norm(Vector a){return std::hypot(std::hypot(a.x,a.y),a.z);}
bool finite(Vector a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
Vector multiply(Vector a,double k){return {a.x*k,a.y*k,a.z*k};}
constexpr double step=.05;
constexpr unsigned ticks=160;
struct Trajectory {
 double friction=-1,gravity=-1;
 std::array<double,ticks+1> distance{},drop{},decay{},fall{};
 void prepare(const Ballistics& b){
  if(friction==b.friction&&gravity==b.gravity_per_tick)return;
  friction=b.friction;gravity=b.gravity_per_tick;distance[0]=drop[0]=fall[0]=0;decay[0]=1;
  for(unsigned i=0;i<ticks;++i){distance[i+1]=distance[i]+decay[i];drop[i+1]=drop[i]+fall[i];decay[i+1]=decay[i]*(1-friction);fall[i+1]=fall[i]*(1-friction)+gravity;}
 }
 std::array<double,2> at(double seconds)const{
  double at=std::clamp(seconds/step,0.,double(ticks));unsigned whole=std::min(unsigned(at),ticks-1);double part=at-whole;
  return {distance[whole]+part*decay[whole],drop[whole]+part*fall[whole]};
 }
 double path(Vector aim,double seconds,double speed)const{
  double length=norm(aim);if(length<1e-10)return 0;aim=multiply(aim,speed/length);double travelled=0;
  for(unsigned i=0;i<ticks&&seconds>1e-12;++i,seconds-=step){double part=std::min(1.,seconds/step);travelled+=norm({aim.x*decay[i],aim.y*decay[i]-fall[i],aim.z*decay[i]})*part;}
  return travelled;
 }
};
}
Result calculate(Vector relative,Vector velocity,bool enabled,int mode,double normal_seconds,const Ballistics& b,double snapshot_age){
 Result out;if(!enabled||!finite(relative)||!finite(velocity)||!std::isfinite(snapshot_age))return out;
 out.distance=norm(relative);
 if(!b.valid||!std::isfinite(b.speed_per_tick)||b.speed_per_tick<=.001||b.speed_per_tick>10000||!std::isfinite(b.friction)||b.friction<0||b.friction>=1||!std::isfinite(b.gravity_per_tick)||b.gravity_per_tick<0||b.gravity_per_tick>1000||!std::isfinite(b.max_distance)||b.max_distance<0){out.status=Status::NoProfile;return out;}
 bool ping=b.ping_valid&&std::isfinite(b.ping_ms)&&b.ping_ms>=0&&b.ping_ms<=5000;
 // RTT measures the round trip. The shot's outbound delay is half of it.
 // Snapshot age is local sampling delay; never add a second, invented inbound RTT.
 out.network_seconds=ping?b.ping_ms*.0005:0;
 double manual=mode==1&&std::isfinite(normal_seconds)?std::clamp(normal_seconds,0.,1.):0;
 double latency=out.network_seconds+std::clamp(snapshot_age,0.,.25)+manual;
 constexpr double maximum=step*ticks;
 double max_flight=maximum-latency;if(max_flight<=0){out.status=Status::OutOfRange;return out;}
 thread_local Trajectory trajectory;trajectory.prepare(b);
 auto target=[&](double flight){double lead=latency+flight;auto travel=trajectory.at(flight);return Vector{relative.x+velocity.x*lead,relative.y+velocity.y*lead+travel[1],relative.z+velocity.z*lead};};
 auto residual=[&](double flight){return norm(target(flight))-b.speed_per_tick*trajectory.at(flight)[0];};
 double low=0,high=0;bool found=residual(0)<=1e-8;
 // Find the first low-arc intersection; moving targets change travel time too.
 for(unsigned i=1;!found&&i<=ticks*2;++i){high=std::min(max_flight,i*step*.5);double error=residual(high);if(!std::isfinite(error))break;if(error<=0){found=true;break;}low=high;if(high>=max_flight)break;}
 if(!found){out.status=Status::OutOfRange;return out;}
 if(high>0)for(unsigned i=0;i<28;++i){double middle=(low+high)*.5;if(residual(middle)>0)low=middle;else high=middle;}
 out.flight_seconds=high;out.lead_seconds=latency+high;auto aim=target(high);out.drop=trajectory.at(high)[1];
 if(b.max_distance>0&&trajectory.path(aim,high,b.speed_per_tick)>b.max_distance+1e-6){out.status=Status::OutOfRange;return out;}
 out.offset={aim.x-relative.x,aim.y-relative.y,aim.z-relative.z};
 if(!finite(out.offset)){out.offset={};out.status=Status::OutOfRange;return out;}
 // Missing ping must not disable distance/gravity prediction. Only the unknown
 // network component is omitted, and the UI explicitly reports that condition.
 out.status=!ping?Status::NoPing:mode==1?Status::Normal:Status::Smart;return out;
}
Vector Tracker::observe(std::uintptr_t id,Vector position,double time){
 if(!id||!finite(position)||!std::isfinite(time))return {};
 if(history_.size()>4096)history_.clear();auto& h=history_[id];auto& samples=h.samples;
 if(!samples.empty()&&time<=samples.back().time)return h.last_velocity;
 bool moved=false;Vector movement{};double motion_dt=h.motion_period;
 if(!samples.empty()){
  auto p=samples.back().position;movement={position.x-p.x,position.y-p.y,position.z-p.z};double delta=norm(movement);
  if(time-samples.back().time>.5||delta>32){samples.clear();h.last_velocity={};h.motion_period=.05;h.last_motion=time;}
  else if(delta>.00001){moved=true;motion_dt=time-h.last_motion;if(motion_dt>=.015&&motion_dt<=.2)h.motion_period=.7*h.motion_period+.3*motion_dt;h.last_motion=time;}
 }else h.last_motion=time;
 samples.push_back({time,position});while(samples.size()>2&&samples[1].time<time-.12)samples.pop_front();
 if(samples.size()<2||time-h.last_motion>std::clamp(h.motion_period*1.6,.075,.16)){h.last_velocity={};return {};}
 double mean_t=0;Vector mean{};
 for(auto& s:samples){mean_t+=s.time-time;mean.x+=s.position.x;mean.y+=s.position.y;mean.z+=s.position.z;}
 double n=double(samples.size());mean_t/=n;mean.x/=n;mean.y/=n;mean.z/=n;double denominator=0;Vector numerator{};
 for(auto& s:samples){double t=s.time-time-mean_t;denominator+=t*t;numerator.x+=t*(s.position.x-mean.x);numerator.y+=t*(s.position.y-mean.y);numerator.z+=t*(s.position.z-mean.z);}
 if(denominator<1e-8){h.last_velocity={};return {};}
 auto velocity=multiply(numerator,1/denominator);
 // A genuine direction reversal should not keep extrapolating the previous run.
 if(moved&&motion_dt>=.015&&motion_dt<=.2&&movement.x*h.last_velocity.x+movement.y*h.last_velocity.y+movement.z*h.last_velocity.z<-.001)velocity=multiply(movement,1/motion_dt);
 if(norm(velocity)>100){samples.clear();samples.push_back({time,position});h.last_velocity={};return {};}
 h.last_velocity=velocity;return velocity;
}
void set_status(Status status){current.store(status);}
void record(const Result& r){set_status(r.status);debug_distance.store(r.distance);debug_flight.store(r.flight_seconds);debug_lead.store(r.lead_seconds);debug_network.store(r.network_seconds);debug_drop.store(r.drop);}
Result diagnostic(){Result r;r.status=current.load();r.distance=debug_distance.load();r.flight_seconds=debug_flight.load();r.lead_seconds=debug_lead.load();r.network_seconds=debug_network.load();r.drop=debug_drop.load();return r;}
const char* status_text(){switch(current.load()){case Status::Normal:return "Баллистика + ручная поправка времени";case Status::Smart:return "Авто: дистанция, полёт, сопротивление, гравитация и половина RTT";case Status::NoProfile:return "Предикт: нет подтверждённого профиля пули";case Status::NoPing:return "Баллистика рассчитана; сетевой пинг недоступен";case Status::OutOfRange:return "Предикт: цель вне достижимой траектории или дальности оружия";default:return "Предикт выключен";}}
}
