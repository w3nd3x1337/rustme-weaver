#pragma once
#include <cmath>
#include <optional>
namespace client_gui::recoil_curve {
struct Keyframe {float time{},minimum{},maximum{};};
inline bool finite(const Keyframe& value){return std::isfinite(value.time)&&std::isfinite(value.minimum)&&std::isfinite(value.maximum)&&value.time>=0&&value.time<=600&&std::abs(value.minimum)<=1000&&std::abs(value.maximum)<=1000;}
inline bool valid(const Keyframe& value){return finite(value)&&value.minimum<=value.maximum;}
inline std::optional<Keyframe> restore(const Keyframe& original,const Keyframe& current){
 if(!valid(original)||!finite(current)||original.time!=current.time)return {};
 auto result=current;if(current.minimum==0)result.minimum=original.minimum;if(current.maximum==0)result.maximum=original.maximum;return result;
}
}
