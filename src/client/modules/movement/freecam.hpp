#pragma once
#include <array>
#include <cstdint>
#include <atomic>
#include <algorithm>
#include <cmath>
namespace client_gui::freecam {
inline bool enabled=false;
inline float speed=8.f;
inline std::atomic<bool> active{false};
struct Controller {
    std::array<double,3> offset{},anchor{};
    uintptr_t world{};
    double previous_time{};
    void reset(){offset={};anchor={};world=0;previous_time=0;}
    bool step(std::array<double,16>& view,const std::array<double,3>& origin,
              uintptr_t current_world,double time,bool on,bool accept_input,
              double forward,double right,double up,bool boost,double units_per_second){
        if(!on||!current_world){reset();return false;}
        for(double value:view)if(!std::isfinite(value)){reset();return false;}
        for(double value:origin)if(!std::isfinite(value)){reset();return false;}
        if(!std::isfinite(time)||!std::isfinite(units_per_second)||!std::isfinite(forward)||!std::isfinite(right)||!std::isfinite(up)){reset();return false;}
        if(world!=current_world){reset();world=current_world;anchor=origin;previous_time=time;}
        double dt=std::clamp(time-previous_time,0.,.1);previous_time=time;
        if(accept_input){
            std::array<double,3> move{};
            for(unsigned i=0;i<3;++i)move[i]=view[i*4]*right-view[i*4+2]*forward;
            move[1]+=up;
            double length=std::hypot(std::hypot(move[0],move[1]),move[2]);
            double scale=dt*std::clamp(units_per_second,1.,50.)*(boost?3.:1.)/std::max(1.,length);
            for(unsigned i=0;i<3;++i)offset[i]+=move[i]*scale;
        }
        std::array<double,3> delta{};
        for(unsigned i=0;i<3;++i)delta[i]=anchor[i]+offset[i]-origin[i];
        for(unsigned row=0;row<4;++row)view[12+row]-=view[row]*delta[0]+view[4+row]*delta[1]+view[8+row]*delta[2];
        return true;
    }
};
inline Controller controller;
inline void reset(){controller.reset();active.store(false);}
}
