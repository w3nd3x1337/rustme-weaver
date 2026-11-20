#pragma once
#include <string>
namespace client_gui::hands {
extern bool enabled,outline,glow,trail,hide_original;
extern int fill,trail_mode;
extern float trail_length,opacity,thickness,radius,brightness,energy_brightness,energy_motion,energy_pulse;
void capture();void composite();void end_frame();void shutdown();const std::string& error();unsigned passes();
}
