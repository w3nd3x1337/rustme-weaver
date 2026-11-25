#pragma once
#include <atomic>
namespace internal_client { struct Frame; }
namespace client_gui::particles {
// Частицы в мире: спавн у игроков и вокруг камеры, проекция теми же матрицами,
// что и рамки ESP. Столкновений с блоками нет — доступа к миру у клиента нет,
// поэтому из исходного модуля перенесены движение, затухание и внешний вид.
extern bool enabled, on_walk, on_players, on_idle, glow;
extern int color_mode;   // 0 — от темы, 1 — радужные
extern int shape;        // Original weaver.tech sprites, indices 0..10
extern float rate, size, lifetime, gravity;
extern std::atomic<unsigned> alive;

void step(const internal_client::Frame& frame, int axis);
void clear();
void capture_world_depth();
void end_depth_frame();
bool depth_visible(float particle_depth,float scene_depth);
void release();
bool textures_ready();
}
