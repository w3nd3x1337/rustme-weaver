#pragma once
#include <cstdint>
#include <vector>
#include <array>
namespace client_gui::aim {
enum class Priority { Distance, Crosshair, Balanced };
struct Candidate {std::uintptr_t id{};double x{},y{},z{};bool visible{};double lead_x{},lead_y{},lead_z{};double distance{};unsigned point{};};
struct Motion {long dx{},dy{};std::uintptr_t target{};};
class Controller {
    std::uintptr_t target_{};
    unsigned point_{};
    double remainder_x_{},remainder_y_{};
public:
    Motion step(const std::vector<Candidate>&,float fov,float smooth,float dt,double gain_x=.15,double gain_y=.15,Priority priority=Priority::Crosshair);
    void reset();
};
bool should_run(bool enabled,bool menu,bool foreground,bool held,bool hidden_cursor,bool always=false);
bool activation_held(bool aiming,bool firing,bool silent);
float fov_radius(float fov,float vertical_scale,float height);
float selection_fov(float configured,float base_fov,float projection_scale);
void draw_fov(const std::array<double,16>& projection,float base_fov=90);
void configure_control(float sensitivity,float base_fov,bool invert,const std::array<double,16>& view,const std::array<double,16>& projection,bool valid=true);
void update(const std::vector<Candidate>&,int axis=0,bool visibility_available=true);
unsigned last_error();
Motion bound_input(Motion,double base_gain);
std::array<double,2> current_gain();
}
