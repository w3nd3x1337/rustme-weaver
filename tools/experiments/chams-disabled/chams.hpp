#pragma once
#include <windows.h>
#include <gl/GL.h>
#include <string>
#include <cstdint>
namespace client_gui::chams {
inline bool enabled=true;
inline int style=0;
inline float opacity=.75f;
void inspect(std::uintptr_t entity,GLenum mode,GLsizei count,GLenum type,const void* indices,bool indexed);
bool begin();
void end();
void shutdown();
unsigned passes();
const std::string& error();
}
