#pragma once
#include <cmath>
namespace client_gui::fov {
inline bool enabled=false;
inline float degrees=100;
template<class T>void projection(T* m){
 if(!enabled||!m||!std::isfinite(degrees)||degrees<30||degrees>150||!std::isfinite(m[0])||!std::isfinite(m[5])||m[5]<=0||std::abs(m[11]+1)>.001||std::abs(m[15])>.001)return;
 T scale=static_cast<T>(1/std::tan(degrees*3.14159265358979323846/360))/m[5];m[0]*=scale;m[5]*=scale;
}
}
