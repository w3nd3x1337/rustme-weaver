#pragma once
#include <array>
namespace client_gui::screen_walk {
struct Context {bool enabled{},only_gui{},menu{},container{},focused{},text{},capture{};};
bool allowed(const Context&);int virtual_key(int glfw_key);
using Bridge=void(*)(bool menu,bool text,bool capture,bool focused);void set_bridge(Bridge);void update();void release();
void set_keys(const std::array<int,7>&);bool movement_key(int vk);bool forward_keyboard();
std::array<int,7> current_keys();
}
