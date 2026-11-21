#include "client/modules/visuals/fov.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/zoom.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/render/zoom.hpp"
#include <atomic>
#include <chrono>
namespace client_gui::zoom {
namespace {lunaris::zoom::Controller controller;std::atomic<float> steps{0};float multiplier=1;auto last=std::chrono::steady_clock::now();}
bool wheel(float value){if(!detail::zoom_on||detail::zoom_mode!=1||detail::menu_open.load())return false;float old=steps.load();while(!steps.compare_exchange_weak(old,old+value)){}return true;}
void next_frame(){auto now=std::chrono::steady_clock::now();float dt=std::chrono::duration<float>(now-last).count();last=now;controller.configure(detail::zoom_on,detail::zoom_mode?lunaris::zoom::Mode::Scroll:lunaris::zoom::Mode::Slider,detail::zoom_strength,detail::zoom_smoothing);controller.scroll(steps.exchange(0));float adjusted=controller.apply(1.f,std::clamp(dt,0.f,.1f));multiplier=std::tan(.5f)/std::tan(adjusted*.5f);}
template<class T>void apply(T* m){if(!m||!std::isfinite(m[0])||!std::isfinite(m[5])||std::abs(m[11]+1)>.001||std::abs(m[15])>.001)return;client_gui::fov::projection(m);client_gui::aspect::projection(m);if(detail::menu_open.load())return;m[0]*=multiplier;m[5]*=multiplier;}
void projection(float* m){apply(m);}void projection(double* m){apply(m);}void reset(){controller.resetView();steps.store(0);multiplier=1;}
}
