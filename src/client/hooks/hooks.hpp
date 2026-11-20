#pragma once
#include <cstddef>
#include <array>
namespace internal_client {
struct Frame;
bool apply_freecam_view(float*,const Frame&,double,bool,const std::array<double,3>&,bool);
void install_hooks();
void remove_hooks();
void observe_translation(double,double,double);
unsigned render_pending();
std::size_t pending_count();
unsigned hurt_cancel_count();
bool aim_depth_ready();
unsigned aim_visible_points();
}
