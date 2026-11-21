#pragma once
#include <cmath>
namespace client_gui::aspect {
inline bool enabled=false;
inline float ratio=1.3333333f;
template<class T> void projection(T* m) {
    if(!enabled||!m||!std::isfinite(ratio)||ratio<.8f||ratio>3.f||!std::isfinite(m[0])||!std::isfinite(m[5])||std::abs(m[11]+1)>.001||std::abs(m[15])>.001)return;
    m[0]=m[5]/static_cast<T>(ratio);
}
}
