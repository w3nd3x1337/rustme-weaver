#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
namespace client_gui::nofall {
inline bool enabled=false;
inline std::atomic<bool> ready{false};
inline std::atomic<unsigned> resets{0};
inline float decode(unsigned raw){raw=(raw>>2)|(raw<<30);float value;std::memcpy(&value,&raw,4);return value;}
inline bool eligible(unsigned raw){float distance=decode(raw);return std::isfinite(distance)&&distance>=.5f&&distance<=128.f;}
}
