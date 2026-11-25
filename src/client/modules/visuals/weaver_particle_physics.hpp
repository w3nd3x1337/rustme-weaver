#pragma once
#include <algorithm>
#include <cmath>
// Port of acid.tech ClientParticle operation_0859/0882/0936 and manager 7349.
// Collision queries are supplied by the host, never replaced with guessed terrain.
namespace client_gui::particles::weaver {
struct Vec {double x=0,y=0,z=0;};
enum class Mode {Swept,Ricochet};
struct Particle {
 Vec position,previous,velocity;float gravity=.0014f,drag=.98f;
 int age=0,lifetime=50,fadeTicks=6;bool dead=false,collide=false;
 Mode mode=Mode::Swept;
 float alpha()const{float fade=std::clamp(float(lifetime-age)/std::max(1,fadeTicks),0.f,1.f);
  float value=std::clamp(std::min(float(age)/std::max(1,std::min(3,fadeTicks)),fade),0.f,1.f);return value*value*(3-2*value);}
 void tick(){
  previous=position;if(dead)return;if(age++>=lifetime){dead=true;return;}
  if(mode==Mode::Ricochet){
   velocity.x*=.9990000128746033;velocity.y*=.9990000128746033;velocity.z*=.9990000128746033;
   position.x+=velocity.x;position.y+=velocity.y;position.z+=velocity.z;
   velocity.x*=.9998000264167786;velocity.y-=.014999999664723873*gravity;velocity.z*=.9998000264167786;
  }else{
   velocity.y-=.04*gravity;
   position.x+=velocity.x;position.y+=velocity.y;position.z+=velocity.z;
   velocity.x*=drag;velocity.y*=drag;velocity.z*=drag;
  }
 }
 Vec interpolated(double partial)const{partial=std::clamp(partial,0.,1.);return {previous.x+(position.x-previous.x)*partial,previous.y+(position.y-previous.y)*partial,previous.z+(position.z-previous.z)*partial};}
};
}
