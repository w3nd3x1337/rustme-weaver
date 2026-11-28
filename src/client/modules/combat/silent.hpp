#pragma once
#include "client/modules/combat/aimbot.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace client_gui::aim::silent {
struct Angles { float yaw{}, pitch{}; };
struct Solution { std::uintptr_t target{}; Angles angles; };
inline std::optional<Angles> preserve_winding(Angles desired,Angles original){
    if(!std::isfinite(desired.yaw)||!std::isfinite(desired.pitch)||std::abs(desired.pitch)>90||!std::isfinite(original.yaw)||!std::isfinite(original.pitch)||std::abs(original.pitch)>90)return std::nullopt;
    double yaw=double(original.yaw)+std::remainder(double(desired.yaw)-original.yaw,360.);
    if(!std::isfinite(yaw))return std::nullopt;
    return Angles{static_cast<float>(yaw),desired.pitch};
}

// View coordinates include the camera translation. Only its rotation is inverted
// here: the input is a direction from the camera to the predicted aim point.
inline std::optional<Solution> solve(const std::vector<Candidate>& candidates,
                                    const std::array<double,16>& view,
                                    int axis, float fov, Priority priority=Priority::Crosshair) {
    if ((axis != 0 && axis != 1) || !std::isfinite(fov) || fov < .001f || fov > 179.9f)
        return std::nullopt;
    for (double value : view) if (!std::isfinite(value)) return std::nullopt;
    // Reject scaled/singular matrices instead of interpreting them as a rotation.
    for (unsigned a = 0; a < 3; ++a) for (unsigned b = 0; b < 3; ++b) {
        double dot = 0;
        for (unsigned row = 0; row < 3; ++row) dot += view[a*4+row]*view[b*4+row];
        if (std::abs(dot - (a == b ? 1. : 0.)) > .01) return std::nullopt;
    }
    constexpr double degrees = 180. / 3.14159265358979323846;
    const Candidate* selected = nullptr;
    double score = 1e30;
    auto eligible=[&](const Candidate& c){
        if(!c.id||!c.visible||!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z)||c.z>=-.001)return false;
        double length=std::hypot(std::hypot(c.x,c.y),c.z);
        if(length<.001||std::acos(std::clamp(-c.z/length,-1.,1.))*degrees>fov*.5)return false;
        return std::isfinite(c.x+c.lead_x)&&std::isfinite(c.y+c.lead_y)&&std::isfinite(c.z+c.lead_z)&&c.z+c.lead_z<-.001;
    };
    const bool has_primary=std::any_of(candidates.begin(),candidates.end(),[&](const auto& c){return !c.point&&eligible(c);});
    const bool has_selected_zone=std::any_of(candidates.begin(),candidates.end(),[&](const auto& c){return c.point<100&&eligible(c);});
    for (const auto& candidate : candidates) {
        if(!eligible(candidate))continue;
        if(candidate.point>=100&&has_selected_zone)continue;
        if(candidate.point&&(has_primary||std::any_of(candidates.begin(),candidates.end(),[&](const auto& c){return c.id==candidate.id&&!c.point&&c.visible&&std::isfinite(c.x)&&std::isfinite(c.y)&&std::isfinite(c.z)&&c.z<-.001;})))continue;
        if (!candidate.id || !candidate.visible || !std::isfinite(candidate.x) ||
            !std::isfinite(candidate.y) || !std::isfinite(candidate.z) || candidate.z >= -.001)
            continue;
        double length = std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);
        double angle = std::acos(std::clamp(-candidate.z / length,-1.,1.))*degrees;
        const double range=candidate.distance>0&&std::isfinite(candidate.distance)?candidate.distance:length;
        const double angular=angle/(fov*.5);
        const double rank=priority==Priority::Distance?range:priority==Priority::Balanced?.65*angular+.35*range/(range+30):angular;
        if (rank >= score) continue;
        // Validate the prediction before it can displace another eligible target.
        double x=candidate.x+candidate.lead_x, y=candidate.y+candidate.lead_y;
        double z=candidate.z+candidate.lead_z;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            std::hypot(std::hypot(x,y),z) < .001) continue;
        selected = &candidate; score = rank;
    }
    if (!selected) return std::nullopt;
    std::array<double,3> direction{};
    const double x=selected->x+selected->lead_x, y=selected->y+selected->lead_y;
    const double z=selected->z+selected->lead_z;
    for (unsigned col=0;col<3;++col)
        direction[col]=view[col*4]*x+view[col*4+1]*y+view[col*4+2]*z;
    const double world_x=axis?direction[2]:direction[0];
    const double world_z=axis?direction[0]:direction[2];
    const double yaw=std::atan2(-world_x,world_z)*degrees;
    const double pitch=-std::atan2(direction[1],std::hypot(world_x,world_z))*degrees;
    if (!std::isfinite(yaw) || !std::isfinite(pitch)) return std::nullopt;
    return Solution{selected->id,{static_cast<float>(std::remainder(yaw,360.)),
                                 static_cast<float>(pitch)}};
}

class BurstTarget {
    std::uintptr_t target_{};
public:
    void reset(){target_=0;}
    std::uintptr_t target() const{return target_;}
    std::optional<Solution> step(const std::vector<Candidate>& candidates,const std::array<double,16>& view,int axis,float fov,Priority priority,bool firing){
        if(!firing)reset();
        if(firing&&target_){
            std::vector<Candidate> tracked;for(const auto& candidate:candidates)if(candidate.id==target_)tracked.push_back(candidate);
            // FOV selects the initial target. During a burst, track that same
            // visible target as recoil moves the camera; never freeze its angle.
            if(auto solution=solve(tracked,view,axis,179.9f,priority))return solution;
        }
        auto solution=solve(candidates,view,axis,fov,priority);
        if(firing&&solution)target_=solution->target;
        return solution;
    }
};

// Layout must come from the current schema. The caller must own a stable packet
// at the serialization boundary; polling an object's address is not sufficient.
struct PacketLayout {size_t size{},yaw{},pitch{};};
inline bool patch_object_image(std::byte* object, std::size_t size,
                               PacketLayout layout,std::uint32_t expected_klass, Angles angles) {
    constexpr std::size_t klass_offset=0x08;
    const auto field_ok=[&](size_t offset){return offset>=12&&offset%4==0&&layout.size>=4&&offset<=layout.size-4;};
    if (!object || layout.size<16||size < layout.size || !expected_klass ||
        !field_ok(layout.yaw)||!field_ok(layout.pitch)||layout.yaw==layout.pitch||
        !std::isfinite(angles.yaw) || !std::isfinite(angles.pitch) ||
        angles.pitch < -90 || angles.pitch > 90) return false;
    std::uint32_t klass{};
    std::memcpy(&klass,object+klass_offset,sizeof(klass));
    if (klass != expected_klass) return false;
    angles.yaw=static_cast<float>(std::remainder(static_cast<double>(angles.yaw),360.));
    std::memcpy(object+layout.yaw,&angles.yaw,sizeof(angles.yaw));
    std::memcpy(object+layout.pitch,&angles.pitch,sizeof(angles.pitch));
    return true;
}
}
