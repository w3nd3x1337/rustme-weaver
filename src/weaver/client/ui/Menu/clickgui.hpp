#pragma once

struct ImFont;
struct ImGuiIO;

namespace weaver::clickgui {

void loadAssets(ImGuiIO& io, float dpi);

void draw(float dpi, ImFont* fallback);

bool& debugOpen();

}
