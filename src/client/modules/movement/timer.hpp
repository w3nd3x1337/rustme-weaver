#pragma once
#include <atomic>
namespace client_gui::timer {
inline bool enabled=false;
inline float multiplier=1.10f;
inline std::atomic<bool> active{false};
inline float interval(float base,float speed) {
    if (!(speed>=1.f && speed<=1.25f)) speed=1.f;
    return base/speed;
}
}
