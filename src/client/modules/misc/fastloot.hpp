#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
namespace client_gui::fastloot {
struct Target { uintptr_t slot{};int x{},y{};uintptr_t stack{}; };
struct Context { uintptr_t screen{};std::vector<Target> targets; };
extern bool enabled,hold_shift,all_slots;
extern int activation;
extern float rate;
extern std::atomic<unsigned> sent,available,confirmed,failed;
void tick(bool focused,bool menu_open,bool text_input,const Context& context);
void release();
}
