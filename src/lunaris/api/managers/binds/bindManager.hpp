#pragma once

#include "api/managers/modules/module.hpp"

#include <string>

namespace lunaris::binds {

void tick(bool menuOpen);

void beginCapture(Module* m);
void beginCapture(BindSetting* setting);
BindSetting* captureSetting();
void cancelCapture();
Module* captureTarget();

std::string keyName(int vk);

bool gameFocused();

}

namespace lunaris::binds {void keyEvent(int,bool);void clearKeys();void mouseBind(int,bool);}
