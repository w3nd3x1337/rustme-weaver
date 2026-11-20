#pragma once
#include <windows.h>
#include <gl/GL.h>
namespace client_gui::fullbright {using Bind=void(APIENTRY*)(GLenum,GLuint);using Upload=void(APIENTRY*)(GLenum,GLint,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,const void*);void upload(Upload,GLenum,GLint,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,const void*);void bind_texture(Bind,GLenum,GLuint);void update();void shutdown();}
