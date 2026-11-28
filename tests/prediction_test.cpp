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
 check(std::abs(result.lead_seconds-result.flight_seconds-b.ping_ms*.001-age)<1e-8,"RTT/age was lost");
}
int main(){try{
 Ballistics b{true,true,25,0,0,100};
 auto straight=calculate({0,0,100},{},true,0,0,b);check(straight.status==Status::Smart&&std::abs(straight.flight_seconds-.2)<1e-9,"straight travel time incorrect");
 intercept({0,0,100},{4,0,0},b,.05);
 b.gravity_per_tick=.05;intercept({0,0,100},{},b,0);intercept({20,7,180},{-3,-1,4},b,.03);
 auto falling=calculate({0,0,100},{},true,0,0,b);check(falling.offset.y>.29,"gravity was not compensated");
 b.friction=.03;intercept({10,-4,120},{4,0,-2},b,.05);intercept({0,30,1},{0,-1,0},b,0);
 b.ping_valid=false;check(calculate({0,0,100},{},true,0,0,b).status==Status::NoPing,"missing ping accepted");b.ping_valid=true;
 b.gravity_per_tick=std::numeric_limits<double>::quiet_NaN();check(calculate({0,0,100},{},true,0,0,b).status==Status::NoProfile,"invalid gravity accepted");
 b.gravity_per_tick=0;b.speed_per_tick=1;b.friction=.3;check(calculate({0,0,100},{},true,0,0,b).status==Status::OutOfRange,"unreachable drag range accepted");
 b.speed_per_tick=25;b.friction=0;check(calculate({0,0,100},{0,0,800},true,0,0,b).status==Status::OutOfRange,"faster receding target accepted");
 std::cout<<"PASS: discrete trajectories, gravity, drag, moving/vertical targets, RTT, snapshot age and unreachable shots\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
