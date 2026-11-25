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

// View coordinates include the camera translation. Only its rotation is inverted
// here: the input is a direction from the camera to the predicted aim point.
inline std::optional<Solution> solve(const std::vector<Candidate>& candidates,
                                    const std::array<double,16>& view,
                                    int axis, float fov) {
    if ((axis != 0 && axis != 1) || !std::isfinite(fov) || fov < 1 || fov > 180)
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
    for (const auto& candidate : candidates) {
        if (!candidate.id || !candidate.visible || !std::isfinite(candidate.x) ||
            !std::isfinite(candidate.y) || !std::isfinite(candidate.z) || candidate.z >= -.001)
            continue;
        double length = std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);
        double angle = std::acos(std::clamp(-candidate.z / length,-1.,1.))*degrees;
        if (angle > fov*.5 || angle >= score) continue;
        // Validate the prediction before it can displace another eligible target.
        double x=candidate.x+candidate.lead_x, y=candidate.y+candidate.lead_y;
        double z=candidate.z+candidate.lead_z;
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            std::hypot(std::hypot(x,y),z) < .001) continue;
        selected = &candidate; score = angle;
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

// Valid only for the captured FireShotPacketData object layout. The caller must
// hold a stable object at the serialization boundary; heap polling is not valid.
// This edits a supplied object image, never the camera or the player's rotation.
inline bool patch_object_image(std::byte* object, std::size_t size,
                               std::uint32_t expected_klass, Angles angles) {
    constexpr std::size_t object_size=0x50, klass_offset=0x08;
    constexpr std::size_t yaw_offset=0x0c, pitch_offset=0x40;
    if (!object || size < object_size || !expected_klass ||
        !std::isfinite(angles.yaw) || !std::isfinite(angles.pitch) ||
        angles.pitch < -90 || angles.pitch > 90) return false;
    std::uint32_t klass{};
    std::memcpy(&klass,object+klass_offset,sizeof(klass));
    if (klass != expected_klass) return false;
    angles.yaw=static_cast<float>(std::remainder(static_cast<double>(angles.yaw),360.));
    std::memcpy(object+yaw_offset,&angles.yaw,sizeof(angles.yaw));
    std::memcpy(object+pitch_offset,&angles.pitch,sizeof(angles.pitch));
    return true;
}
}
