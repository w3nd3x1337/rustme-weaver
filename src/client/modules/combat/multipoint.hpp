#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>
namespace client_gui::aim {
struct Point { double x{},y{},z{}; unsigned index{}; };
struct PixelPoint { double x{},y{},depth{}; bool valid{}; };
inline Point transform(const std::array<double,16>& m,Point p) {
    return {m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14],p.index};
}
inline std::vector<Point> points(double width,double height,double depth,int part,bool enabled) {
    if(!std::isfinite(width)||!std::isfinite(height)||!std::isfinite(depth)||width<=0||height<=0||depth<=0)return {};
    double center=height*(part==0?.92:part==1?.63:.16);
    double rx=width*.32,rz=depth*.32,ry=height*(part==0?.055:part==1?.10:.08);
    ry=std::min({ry,center*.8,(height-center)*.8});
    std::vector<Point> out{{0,center,0,0}};
    if(!enabled)return out;
    for(double y:{center-ry,center+ry})for(double x:{-rx,rx})for(double z:{-rz,rz})out.push_back({x,y,z,static_cast<unsigned>(out.size())});
    for(Point p:std::array<Point,6>{{{-rx,center,0},{rx,center,0},{0,center-ry,0},{0,center+ry,0},{0,center,-rz},{0,center,rz}}}){p.index=static_cast<unsigned>(out.size());out.push_back(p);}
    return out;
}
struct Probe {Point local;int part;};
inline std::vector<Probe> probes(double width,double height,double depth,int part,bool multipoints,bool silent){
    std::vector<Probe> result;for(auto point:points(width,height,depth,part,multipoints))result.push_back({point,part});
    if(silent&&multipoints)for(int other=0;other<3;++other)if(other!=part){
        auto fallback=points(width,height,depth,other,false);if(!fallback.empty()){fallback[0].index=100+unsigned(other);result.push_back({fallback[0],other});}
    }
    return result;
}
inline Point front_surface(const std::array<double,16>& model,Point local,double width,double height,double depth,int part) {
    auto center=points(width,height,depth,part,false);
    if(center.empty())return transform(model,local);
    double cy=center[0].y,ry=std::min({height*(part==0?.055:part==1?.10:.08),cy*.8,(height-cy)*.8});
    std::array<double,3> eye{},direction{},lo{-width*.32,cy-ry,-depth*.32},hi{width*.32,cy+ry,depth*.32};
    for(int i=0;i<3;++i)eye[i]=-(model[i*4]*model[12]+model[i*4+1]*model[13]+model[i*4+2]*model[14]);
    direction={local.x-eye[0],local.y-eye[1],local.z-eye[2]};
    double enter=0,exit=1;
    for(int i=0;i<3;++i){if(std::abs(direction[i])<1e-9){if(eye[i]<lo[i]||eye[i]>hi[i])return transform(model,local);continue;}double a=(lo[i]-eye[i])/direction[i],b=(hi[i]-eye[i])/direction[i];if(a>b)std::swap(a,b);enter=std::max(enter,a);exit=std::min(exit,b);}
    if(enter>exit)return transform(model,local);
    return transform(model,{eye[0]+direction[0]*enter,eye[1]+direction[1]*enter,eye[2]+direction[2]*enter,local.index});
}
inline PixelPoint project_point(const std::array<double,16>& p,Point v,const std::array<int,4>& viewport) {
    double x=p[0]*v.x+p[4]*v.y+p[8]*v.z+p[12],y=p[1]*v.x+p[5]*v.y+p[9]*v.z+p[13],z=p[2]*v.x+p[6]*v.y+p[10]*v.z+p[14],w=p[3]*v.x+p[7]*v.y+p[11]*v.z+p[15];
    if(!std::isfinite(w)||w<=1e-6||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>w||std::abs(y)>w||z < -w||z>w)return {};
    return {viewport[0]+(x/w+1)*viewport[2]*.5,viewport[1]+(y/w+1)*viewport[3]*.5,(z/w+1)*.5,true};
}
inline bool depth_visible(const std::array<double,16>& projection,Point point,float scene_depth,const std::array<int,4>& viewport) {
    if(!std::isfinite(scene_depth)||scene_depth<0||scene_depth>=1)return false;
    double distance=std::hypot(std::hypot(point.x,point.y),point.z);
    if(distance<=.2)return false;
    double near_factor=std::max(0.,(distance-.12)/distance),far_factor=(distance+.22)/distance;
    auto near_sample=project_point(projection,{point.x*near_factor,point.y*near_factor,point.z*near_factor},viewport);
    auto far_sample=project_point(projection,{point.x*far_factor,point.y*far_factor,point.z*far_factor},viewport);
    if(!near_sample.valid||!far_sample.valid)return false;
    constexpr double epsilon=1.2e-7;
    return scene_depth+epsilon>=near_sample.depth&&scene_depth-epsilon<=far_sample.depth;
}
}
