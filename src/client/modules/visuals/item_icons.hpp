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
using Resolver=bool(*)(const std::string&,Icon&);
void set_resolver(Resolver);
void release();
}
