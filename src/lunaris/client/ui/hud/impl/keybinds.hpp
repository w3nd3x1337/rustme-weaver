#pragma once
#include "client/ui/hud/style.hpp"

namespace lunaris::hud {

namespace style {
struct Metrics;
}

namespace keybinds {

struct Row {
    const char* name = "";
    const char* key = "";
    float active = 0.0f;
    float appear = 1.0f;
};

struct Size {
    float w = 0.0f;
    float h = 0.0f;
};

Size measure(const style::Metrics& m, const Row* rows, int count,const char* title="Binds");

void draw(float x, float y, const style::Metrics& m, const Row* rows, int count, float alpha, const char* title="Binds", style::Icon icon=style::Icon::Keyboard);

}
}
