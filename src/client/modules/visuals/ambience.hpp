#pragma once
#include <string>
#include <atomic>
#include <cstdint>
namespace client_gui::ambience {
extern bool enabled;
extern int preset,time_preset;
extern std::atomic<bool> time_ready;
std::int64_t selected_time(int mode) noexcept;
extern float brightness,rotation;
void next_frame();void draw();void shutdown();const std::string& error();
}
