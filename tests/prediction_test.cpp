#include "client/modules/combat/prediction.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>
#include <algorithm>
using namespace client_gui::prediction;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static Vector simulate(Vector direction,double time,const Ballistics& b){
 double length=std::hypot(std::hypot(direction.x,direction.y),direction.z);
 Vector speed{direction.x/length*b.speed_per_tick,direction.y/length*b.speed_per_tick,direction.z/length*b.speed_per_tick},position{};
 while(time>1e-12){double part=std::min(1.,time/.05);position.x+=speed.x*part;position.y+=speed.y*part;position.z+=speed.z*part;time-=.05;
  speed.x*=1-b.friction;speed.y=speed.y*(1-b.friction)-b.gravity_per_tick;speed.z*=1-b.friction;
 }return position;
}
static void intercept(Vector relative,Vector velocity,Ballistics b,double age){
 auto result=calculate(relative,velocity,true,0,0,b,age);check(result.status==Status::Smart,"reachable target rejected");
 Vector direction{relative.x+result.offset.x,relative.y+result.offset.y,relative.z+result.offset.z};
 auto actual=simulate(direction,result.flight_seconds,b);
 Vector wanted{relative.x+velocity.x*result.lead_seconds,relative.y+velocity.y*result.lead_seconds,relative.z+velocity.z*result.lead_seconds};
 check(std::hypot(std::hypot(actual.x-wanted.x,actual.y-wanted.y),actual.z-wanted.z)<1e-5,"simulated bullet missed calculated intercept");
 check(std::abs(result.lead_seconds-result.flight_seconds-b.ping_ms*.0005-age)<1e-8,"one-way RTT/age was lost");
}
int main(){try{
 Ballistics b{true,true,25,0,0,100};
 auto straight=calculate({0,0,100},{},true,0,0,b);check(straight.status==Status::Smart&&std::abs(straight.flight_seconds-.2)<1e-9,"straight travel time incorrect");
 intercept({0,0,100},{4,0,0},b,.05);
 b.gravity_per_tick=.05;intercept({0,0,100},{},b,0);intercept({20,7,180},{-3,-1,4},b,.03);
 auto falling=calculate({0,0,100},{},true,0,0,b);check(falling.offset.y>.29,"gravity was not compensated");
 b.friction=.03;intercept({10,-4,120},{4,0,-2},b,.05);intercept({0,30,1},{0,-1,0},b,0);
 b.ping_valid=false;auto no_ping=calculate({0,0,100},{4,0,0},true,0,0,b);check(no_ping.status==Status::NoPing&&no_ping.flight_seconds>0&&no_ping.offset.x>0&&no_ping.offset.y>0&&no_ping.network_seconds==0,"missing ping disabled ballistics or invented latency");b.ping_valid=true;
 b.gravity_per_tick=std::numeric_limits<double>::quiet_NaN();check(calculate({0,0,100},{},true,0,0,b).status==Status::NoProfile,"invalid gravity accepted");
 b.gravity_per_tick=0;b.speed_per_tick=1;b.friction=.3;check(calculate({0,0,100},{},true,0,0,b).status==Status::OutOfRange,"unreachable drag range accepted");
 b.speed_per_tick=25;b.friction=0;check(calculate({0,0,100},{0,0,800},true,0,0,b).status==Status::OutOfRange,"faster receding target accepted");
 // Distance and ping are independent: range comes from geometry; RTT changes time.
 b={true,true,22.5,.02,.06499999761581421,100};
 double previous_flight=0,previous_lead=0;
 for(double range:{5.,15.,50.,100.,200.,300.}){
  auto r=calculate({0,0,range},{5,0,0},true,0,0,b);
  check(r.status==Status::Smart&&r.distance==range&&r.flight_seconds>previous_flight&&r.lead_seconds>previous_lead,"near/far prediction is not monotonic");
  intercept({0,0,range},{5,0,0},b,0);
  previous_flight=r.flight_seconds;previous_lead=r.lead_seconds;
  std::cout<<"range="<<range<<" flight_ms="<<r.flight_seconds*1000<<" lead_ms="<<r.lead_seconds*1000<<" lateral="<<r.offset.x<<'\n';
 }
 auto near=calculate({0,0,10},{5,0,0},true,0,0,b),far=calculate({0,0,200},{5,0,0},true,0,0,b);
 check(far.offset.x>near.offset.x*3,"far target needs more lead");
 b.ping_ms=200;auto high_ping=calculate({0,0,10},{5,0,0},true,0,0,b);
 check(high_ping.distance==near.distance&&std::abs(high_ping.network_seconds-.1)<1e-9&&high_ping.offset.x>near.offset.x,"ping must affect time, not measured distance");
 auto manual_near=calculate({0,0,10},{5,0,0},true,1,.05,b),manual_far=calculate({0,0,200},{5,0,0},true,1,.05,b);
 check(manual_far.offset.x>manual_near.offset.x&&manual_far.flight_seconds>0,"manual correction replaced flight time");
 b.max_distance=30;check(calculate({0,0,100},{},true,0,0,b).status==Status::OutOfRange,"weapon range was ignored");b.max_distance=0;
 auto incoming=calculate({0,0,100},{0,0,-5},true,0,0,b),outgoing=calculate({0,0,100},{0,0,5},true,0,0,b);
 check(incoming.flight_seconds<outgoing.flight_seconds,"radial target speed was ignored");
 // Reusing trajectory tables must not leak another weapon's gravity/drag.
 for(unsigned i=0;i<100;++i){b.speed_per_tick=i%2?8.:30.;b.friction=i%3?.01:.06;b.gravity_per_tick=i%2?.05:.08;intercept({10,4,80},{-3,1,4},b,.02);}
 Tracker tracker;Vector v{};
 for(int i=0;i<=100;++i)v=tracker.observe(1,{i*.05*5,0,0},i*.05);
 check(std::abs(v.x-5)<1e-6,"constant target velocity incorrect");
 auto duplicate=tracker.observe(1,{999,0,0},5);check(duplicate.x==v.x,"duplicate frame corrupted velocity");
 v=tracker.observe(1,{24.75,0,0},5.05);check(v.x<0,"reversal retained old direction");
 for(int i=1;i<=5;++i)v=tracker.observe(1,{24.75,0,0},5.05+i*.05);
 check(std::abs(v.x)<1e-6,"stopped target retained lead");
 v=tracker.observe(1,{1000,0,0},5.4);check(v.x==0,"teleport created extreme velocity");
 check(calculate({0,0,100},{5,0,0},false,0,0,b).status==Status::Off,"disabled prediction active");
 std::cout<<"PASS: near/far flight, current-profile coefficients, drag/gravity, radial movement, half RTT, unknown ping, weapon range, turn/stop/teleport and duplicate snapshots\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
