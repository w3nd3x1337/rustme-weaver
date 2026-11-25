#pragma once
#include "imgui.h"
namespace client_gui::island_blur {
void begin_frame();
void prepare();
void capture_before(ImDrawList*);
void background(ImDrawList*,float strength);
void release();
void panel(ImDrawList*,ImVec2 lo,ImVec2 hi,float radius,float strength);
bool ready();
}
