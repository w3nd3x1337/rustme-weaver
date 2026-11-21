#pragma once
#include <atomic>
namespace client_gui::viewmodel {
// Сдвиг, поворот и масштаб модели в руках от первого лица.
// Применяется один раз за проход отрисовки рук, поверх трансформации самой игры.
inline bool enabled=false;
inline float offset_x=0, offset_y=0, offset_z=0, scale=1;
inline float pitch=0, yaw=0, roll=0;
inline std::atomic<bool> active{false};
inline void reset(){active.store(false);}
}
