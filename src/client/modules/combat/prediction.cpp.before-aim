#include "client/modules/combat/prediction.hpp"
#include <cmath>
#include <algorithm>
#include <atomic>
namespace client_gui::prediction {
namespace {std::atomic<Status> current{Status::Off};double norm(Vector a){return std::hypot(std::hypot(a.x,a.y),a.z);}bool finite(Vector a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}Vector multiply(Vector a,double k){return {a.x*k,a.y*k,a.z*k};}}
Result calculate(Vector relative,Vector velocity,bool enabled,int mode,double normal_seconds,const Ballistics& b){Result out;if(!enabled||!finite(relative)||!finite(velocity))return out;if(mode==1){if(!std::isfinite(normal_seconds))return out;out.lead_seconds=std::clamp(normal_seconds,0.,1.);out.offset=multiply(velocity,out.lead_seconds);out.status=Status::Normal;return out;}
 if(!b.valid||!std::isfinite(b.speed_per_tick)||b.speed_per_tick<=.001||!std::isfinite(b.friction)||b.friction<0||b.friction>=1){out.status=Status::NoProfile;return out;}if(!b.ping_valid||!std::isfinite(b.ping_ms)||b.ping_ms<0||b.ping_ms>5000){out.status=Status::NoPing;return out;}
 // Profile values are in the game's fixed 20-Hz projectile step; friction is fractional velocity loss per step.
 double latency=b.ping_ms*.001,flight=0,lead=latency;for(int i=0;i<12;++i){Vector target{relative.x+velocity.x*lead,relative.y+velocity.y*lead,relative.z+velocity.z*lead};double distance=norm(target),ticks;if(b.friction<1e-7)ticks=distance/b.speed_per_tick;else {double remaining=1-distance*b.friction/b.speed_per_tick;if(remaining<=0){out.status=Status::OutOfRange;return out;}ticks=std::log(remaining)/std::log1p(-b.friction);}double next=ticks/20.;if(!std::isfinite(next)||next<0||next+latency>3){out.status=Status::OutOfRange;return out;}double difference=std::abs(next-flight);flight=next;lead=flight+latency;if(difference<.00001)break;}
 out.offset=multiply(velocity,lead);out.flight_seconds=flight;out.lead_seconds=lead;out.status=Status::Smart;return out;
}
Vector Tracker::observe(std::uintptr_t id,Vector position,double time){if(!id||!finite(position)||!std::isfinite(time))return {};if(history_.size()>4096)history_.clear();auto& h=history_[id];auto& samples=h.samples;if(!samples.empty()&&time<=samples.back().time)return h.last_velocity;
 if(!samples.empty()){auto p=samples.back().position;double delta=norm({position.x-p.x,position.y-p.y,position.z-p.z});if(time-samples.back().time>.5||delta>32){samples.clear();h.last_velocity={};}else if(delta>.00001)h.last_motion=time;}else h.last_motion=time;
 samples.push_back({time,position});while(samples.size()>2&&samples[1].time<time-.12)samples.pop_front();if(samples.size()<2||time-h.last_motion>.12){h.last_velocity={};return {};}
 double mean_t=0;Vector mean{};for(auto& s:samples){mean_t+=s.time-time;mean.x+=s.position.x;mean.y+=s.position.y;mean.z+=s.position.z;}double n=(double)samples.size();mean_t/=n;mean.x/=n;mean.y/=n;mean.z/=n;double denominator=0;Vector numerator{};for(auto& s:samples){double t=s.time-time-mean_t;denominator+=t*t;numerator.x+=t*(s.position.x-mean.x);numerator.y+=t*(s.position.y-mean.y);numerator.z+=t*(s.position.z-mean.z);}if(denominator<1e-8){h.last_velocity={};return {};}
 auto velocity=multiply(numerator,1/denominator);if(norm(velocity)>100){samples.clear();samples.push_back({time,position});h.last_velocity={};return {};}h.last_velocity=velocity;return velocity;
}
void set_status(Status status){current.store(status);}const char* status_text(){switch(current.load()){case Status::Normal:return "Обычный: заданное время упреждения";case Status::Smart:return "Умный: профиль оружия + пинг игры";case Status::NoProfile:return "Умный: нет активного профиля пули";case Status::NoPing:return "Умный: нет данных пинга";case Status::OutOfRange:return "Умный: цель вне расчётной дальности";default:return "Предикт выключен";}}
}
