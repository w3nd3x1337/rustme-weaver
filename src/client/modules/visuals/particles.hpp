#pragma once
#include <atomic>
namespace internal_client { struct Frame; }
namespace client_gui::particles {
// Частицы в мире: спавн у игроков и вокруг камеры, проекция теми же матрицами,
// что и рамки ESP. Столкновений с блоками нет — доступа к миру у клиента нет,
// поэтому из исходного модуля перенесены движение, затухание и внешний вид.
extern bool enabled, on_walk, on_players, on_idle, glow;
extern int color_mode;   // 0 — от темы, 1 — радужные
extern int shape;        // 0 — орбиз, 1 — звёзды, 2 — сердечки
extern float rate, size, lifetime, gravity;
extern std::atomic<unsigned> alive;

void step(const internal_client::Frame& frame, int axis);
void clear();
}
