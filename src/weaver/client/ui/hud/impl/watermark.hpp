#pragma once

struct ImVec2;

namespace weaver::hud {

struct HudDrag;

namespace style {
struct Metrics;
}

namespace watermark {

struct Data {
    const char* user = "";
    const char* server = "";
    int fps = 0;
    int seconds = 0;
    bool showUser = true;
    bool showFps = true;
    bool showTime = true;
    bool showServer = true;
};

void draw(float dpi, const style::Metrics& m, const Data& d, bool canDrag, ::ImVec2& posPx,
          HudDrag& drag, ImVec2* bounds=nullptr);

}
}
