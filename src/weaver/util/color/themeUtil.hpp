#pragma once

#include "util/color/colorUtil.hpp"

namespace weaver::theme {

using color::Color;

struct Palette {
    Color accent;
    Color accentAlt;
    Color panel;
    Color panelTop;
    Color panelBottom;
    Color panelEdge;
    Color outline;
    Color row;
    Color chip;
    Color chipHover;
    Color hover;
    Color track;
    Color boxBorder;
    Color separator;
    Color title;
    Color text;
    Color dim;
    Color onAccent;
    Color danger;
    Color good;
    Color warn;
    Color shadow;
    Color white;
    bool gradient = false;
};

int count();
int current();
void set(int index);
void set_accent(ImU32 color);
const char* name(int index);
bool gradient(int index);
Color accentA(int index);
Color accentB(int index);

const Palette& p();
Color accent(float t);

}
