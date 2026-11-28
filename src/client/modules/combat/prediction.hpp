#pragma once
#include <cstdint>
#include <deque>
#include <unordered_map>
namespace client_gui::prediction {
struct Vector {double x{},y{},z{};};
struct Ballistics {bool valid{},ping_valid{};double speed_per_tick{},friction{},gravity_per_tick{},ping_ms{};bool measured_ping{};double max_distance{};};
enum class Status {Off,Normal,Smart,NoProfile,NoPing,OutOfRange};
struct Result {Vector offset;double flight_seconds{},lead_seconds{};Status status=Status::Off;double distance{},network_seconds{},drop{};};
Result calculate(Vector relative,Vector velocity,bool enabled,int mode,double normal_seconds,const Ballistics&,double snapshot_age=0);
const char* status_text();void set_status(Status);
void record(const Result&);Result diagnostic();
class Tracker {
 struct Sample {double time;Vector position;};struct History {std::deque<Sample> samples;double last_motion{},motion_period=.05;Vector last_velocity;};std::unordered_map<std::uintptr_t,History> history_;
public:Vector observe(std::uintptr_t,Vector,double time);void reset(){history_.clear();}
};
}
