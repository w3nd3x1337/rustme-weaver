#pragma once
#include <string>
#include <vector>
#include "imgui.h"
namespace client_gui::display {
struct Status {bool valid=false;int health{},max_health{},hydration{},calories{},comfort{},temperature{},humidity{},radiation{},bleeding{};};
struct Target {std::string name;float distance{};};
struct Data {std::string user;Status status;Target target;bool chat_open{};};
void set_chat_open(bool);bool chat_open();void set_scene_data(const Data&);bool captures_mouse(float x,float y,bool down);void register_drag_region(ImVec2,ImVec2);
struct Metric {std::string name,value;};
std::vector<Metric> active_status(const Status&,float cold,float hot);
void set_data(Data);void draw();
}
