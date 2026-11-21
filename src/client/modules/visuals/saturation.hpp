#pragma once
#include <string>
namespace client_gui::saturation {
extern bool enabled;
extern float strength;
void apply();void shutdown();const std::string& error();
}
