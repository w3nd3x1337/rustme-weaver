#pragma once
#include <string>
#include <windows.h>
#include <gl/GL.h>
namespace client_gui::items {
// Иконка предмета в атласе игры: страница атласа — обычная GL-текстура,
// плюс прямоугольник UV внутри неё.
struct Icon { GLuint atlas{}; float u0{}, v0{}, u1{}, v1{}; };

// Иконка по рустовому имени предмета (element_name из NBT) или nullptr, если её нет.
const Icon* find(const std::string& name);
// Client's Russian item localization, then readable identifier if unknown.
std::string display_name(const std::string& identifier);
unsigned registered();
void release();
}
