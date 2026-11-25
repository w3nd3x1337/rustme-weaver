#pragma once
#include <string>
#include <iosfwd>
#include <cstdint>
#include <vector>
namespace client_gui::display {
struct Status {bool valid=false;int health{},max_health{},hydration{},calories{},comfort{},temperature{},humidity{},radiation{},bleeding{};};
struct Target {std::string name;float distance{};};
struct Data {std::string user;Status status;Target target;bool chat_open{};double ping_ms=-1;bool position_valid=false;double position_x=0,position_z=0;std::uint64_t position_world=0,position_tick=0;};
void set_chat_open(bool);bool chat_open();void set_scene_data(const Data&);bool captures_mouse(float x,float y,bool down);
struct Metric {std::string name,value;};
std::vector<Metric> active_status(const Status&,float cold,float hot);
void set_data(Data);void draw();
void save_positions(std::ostream&);
bool load_positions(std::istream&);
void save_array_position(std::ostream&);
bool load_array_position(std::istream&);
}
