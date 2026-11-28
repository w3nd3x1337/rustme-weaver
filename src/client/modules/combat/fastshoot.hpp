#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
namespace client_gui::fastshoot {
inline std::atomic<bool> enabled{false};
inline float multiplier=1.25f;
inline int burst=3;
inline std::atomic<bool> active{false};
inline std::atomic<std::int64_t> original_rate{0},local_rate{0};
// Bounds come from the current cadence class's validated constructor message.
inline std::int64_t scaled_rate(std::int64_t original,float scale){
 constexpr std::int64_t max_rate=60000000000LL;
 if(original<1||original>max_rate||!std::isfinite(scale)||scale<1||scale>2)return 0;
 long double value=static_cast<long double>(original)*scale;
 return value>=max_rate?max_rate:static_cast<std::int64_t>(value);
}
}
