#include "client/modules/combat/prediction.hpp"
#include <cmath>
#include <algorithm>
#include <atomic>
#include <array>
namespace client_gui::prediction {
namespace {std::atomic<Status> current{Status::Off};double norm(Vector a){return std::hypot(std::hypot(a.x,a.y),a.z);}bool finite(Vector a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}Vector multiply(Vector a,double k){return {a.x*k,a.y*k,a.z*k};}}
Result calculate(Vector relative,Vector velocity,bool enabled,int mode,double normal_seconds,const Ballistics& b,double snapshot_age){
 Result out;if(!enabled||!finite(relative)||!finite(velocity)||!std::isfinite(snapshot_age))return out;
 double age=std::clamp(snapshot_age,0.,.25);
 if(mode==1){if(!std::isfinite(normal_seconds))return out;double network=b.ping_valid&&std::isfinite(b.ping_ms)&&b.ping_ms>=0&&b.ping_ms<=5000?b.ping_ms*.0005:0;out.lead_seconds=std::clamp(normal_seconds,0.,1.)+network+age;out.offset=multiply(velocity,out.lead_seconds);out.status=Status::Normal;return out;}
 if(!b.valid||!std::isfinite(b.speed_per_tick)||b.speed_per_tick<=.001||b.speed_per_tick>10000||!std::isfinite(b.friction)||b.friction<0||b.friction>=1||!std::isfinite(b.gravity_per_tick)||std::abs(b.gravity_per_tick)>1000){out.status=Status::NoProfile;return out;}
 if(!b.ping_valid||!std::isfinite(b.ping_ms)||b.ping_ms<0||b.ping_ms>5000){out.status=Status::NoPing;return out;}
 // Position advances first, then drag and gravity change the next 20-Hz step.
 // Fractional steps interpolate the actual segment, avoiding log/continuous-drag errors.
 constexpr double step=.05,max_lead=8.;constexpr unsigned ticks=160;
 std::array<double,ticks+1> distance{},drop{},decay{},fall_velocity{};decay[0]=1;
 for(unsigned i=0;i<ticks;++i){distance[i+1]=distance[i]+decay[i];drop[i+1]=drop[i]+fall_velocity[i];decay[i+1]=decay[i]*(1-b.friction);fall_velocity[i+1]=fall_velocity[i]*(1-b.friction)+b.gravity_per_tick;}
 double latency=b.ping_ms*.001+age; // observed target age plus outbound command delay: one RTT.
 double max_flight=max_lead-latency;
 auto terms=[&](double seconds){double at=std::clamp(seconds/step,0.,double(ticks));unsigned whole=std::min(unsigned(at),ticks-1);double fraction=at-whole;return std::array<double,2>{distance[whole]+fraction*decay[whole],drop[whole]+fraction*fall_velocity[whole]};};
 auto target=[&](double flight){double lead=latency+flight;auto travel=terms(flight);return Vector{relative.x+velocity.x*lead,relative.y+velocity.y*lead+travel[1],relative.z+velocity.z*lead};};
 auto residual=[&](double flight){return norm(target(flight))-b.speed_per_tick*terms(flight)[0];};
 double low=0,high=0;bool found=residual(0)<=1e-8;
 for(unsigned i=1;!found&&i<=ticks*2;++i){high=std::min(max_flight,i*step*.5);double error=residual(high);if(!std::isfinite(error))break;if(error<=0){found=true;break;}low=high;if(high>=max_flight)break;}
 if(!found){out.status=Status::OutOfRange;return out;}
 if(high>0)for(unsigned i=0;i<36;++i){double middle=(low+high)*.5;if(residual(middle)>0)low=middle;else high=middle;}
 out.flight_seconds=high;out.lead_seconds=latency+high;auto aim=target(high);
 out.offset={aim.x-relative.x,aim.y-relative.y,aim.z-relative.z};
 if(!finite(out.offset)){out={};out.status=Status::OutOfRange;return out;}
 out.status=Status::Smart;return out;
}
Vector Tracker::observe(std::uintptr_t id,Vector position,double time){if(!id||!finite(position)||!std::isfinite(time))return {};if(history_.size()>4096)history_.clear();auto& h=history_[id];auto& samples=h.samples;if(!samples.empty()&&time<=samples.back().time)return h.last_velocity;
 if(!samples.empty()){auto p=samples.back().position;double delta=norm({position.x-p.x,position.y-p.y,position.z-p.z});if(time-samples.back().time>.5||delta>32){samples.clear();h.last_velocity={};}else if(delta>.00001)h.last_motion=time;}else h.last_motion=time;
 samples.push_back({time,position});while(samples.size()>2&&samples[1].time<time-.12)samples.pop_front();if(samples.size()<2||time-h.last_motion>.12){h.last_velocity={};return {};}
 double mean_t=0;Vector mean{};for(auto& s:samples){mean_t+=s.time-time;mean.x+=s.position.x;mean.y+=s.position.y;mean.z+=s.position.z;}double n=(double)samples.size();mean_t/=n;mean.x/=n;mean.y/=n;mean.z/=n;double denominator=0;Vector numerator{};for(auto& s:samples){double t=s.time-time-mean_t;denominator+=t*t;numerator.x+=t*(s.position.x-mean.x);numerator.y+=t*(s.position.y-mean.y);numerator.z+=t*(s.position.z-mean.z);}if(denominator<1e-8){h.last_velocity={};return {};}
 auto velocity=multiply(numerator,1/denominator);if(norm(velocity)>100){samples.clear();samples.push_back({time,position});h.last_velocity={};return {};}h.last_velocity=velocity;return velocity;
}
void set_status(Status status){current.store(status);}const char* status_text(){switch(current.load()){case Status::Normal:return "Обычный: задержка + половина RTT + возраст снимка";case Status::Smart:return "Умный: траектория, сопротивление, гравитация и RTT";case Status::NoProfile:return "Умный: нет активного профиля пули";case Status::NoPing:return "Умный: нет данных пинга";case Status::OutOfRange:return "Умный: нет достижимой траектории перехвата";default:return "Предикт выключен";}}
}
