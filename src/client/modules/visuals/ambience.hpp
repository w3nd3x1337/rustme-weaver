#pragma once
#include <string>
namespace client_gui::ambience {
extern bool enabled;
extern int preset;
extern float brightness,rotation;
void next_frame();void draw();void shutdown();const std::string& error();
}
