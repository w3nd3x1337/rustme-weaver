#pragma once
#include <atomic>
#include <cstdint>
#include <vector>
#include <string>
namespace client_gui::fastloot {
struct Target { uintptr_t slot{};int x{},y{};uintptr_t stack{};std::string identifier;bool equipment{}; };
struct Context { uintptr_t screen{};std::vector<Target> targets;bool corpse{}; };
struct Input { bool focused{},menu_open{},text_input{},activation_down{},left_down{};int cursor_x{},cursor_y{};uint64_t now{}; };
using ActionSender=bool(*)(const Context&,const Target&,bool armor,bool shift);
void set_action_sender(ActionSender sender);
extern std::atomic<bool> direct_ready;
extern bool enabled,hold_shift,all_slots,instant;
extern int activation;
extern float rate;
extern std::atomic<unsigned> sent,available,confirmed,failed;
void tick(bool focused,bool menu_open,bool text_input,const Context& context);
void tick(const Input& input,const Context& context);
void release();
}
