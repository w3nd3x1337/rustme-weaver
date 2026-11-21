#include "client/modules/visuals/saturation.hpp"
#include "client/ui/Menu/guiState.hpp"
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum,GLuint);
typedef void(APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei,const GLuint*);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei,GLuint*);
typedef void(APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum,GLsizei,GLenum,const void*);
#include "backends/imgui_impl_opengl3_loader.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace client_gui::saturation {
bool enabled=false;float strength=1.3f;
namespace {
using Uniform=void(APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat,GLfloat);
Uniform uniform{};
GLuint shader_program{},texture{};int width{},height{};std::string failure;
GLuint compile(GLenum type,const char* source){GLuint s=glCreateShader(type);glShaderSource(s,1,&source,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char msg[1024]{};glGetShaderInfoLog(s,1024,nullptr,msg);glDeleteShader(s);throw std::runtime_error(msg);}return s;}
void initialize(){
 if(shader_program)return;
 uniform=reinterpret_cast<Uniform>(wglGetProcAddress("glUniform4f"));if(!uniform)throw std::runtime_error("glUniform4f unavailable");
 const char* vertex="#version 120\nvarying vec2 uv;void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}";
 const char* fragment="#version 120\nuniform sampler2D Scene;uniform vec4 Strength;varying vec2 uv;void main(){vec4 c=texture2D(Scene,uv);float l=dot(c.rgb,vec3(.2126,.7152,.0722));gl_FragColor=vec4(clamp(mix(vec3(l),c.rgb,Strength.x),0.,1.),c.a);}";
 GLuint v=compile(GL_VERTEX_SHADER,vertex),f=0,p=0;
 try{f=compile(GL_FRAGMENT_SHADER,fragment);p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Saturation shader link failed");shader_program=p;glGenTextures(1,&texture);}
 catch(...){if(p)glDeleteProgram(p);if(f)glDeleteShader(f);glDeleteShader(v);throw;}
 glDeleteShader(v);glDeleteShader(f);
}
}
const std::string& error(){return failure;}
void apply(){
 if(!enabled||!failure.empty()||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context)return;
 GLint viewport[4]{},program{},active{},bound{},sampler{},read_fb{},draw_fb{};
 glGetIntegerv(GL_VIEWPORT,viewport);if(viewport[0]||viewport[1]||viewport[2]<1||viewport[3]<1||viewport[2]>16384||viewport[3]>16384)return;
 glGetIntegerv(0x8CAA,&read_fb);glGetIntegerv(0x8CA6,&draw_fb);if(read_fb!=draw_fb)return;
 glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
 using BindSampler=void(APIENTRY*)(GLuint,GLuint);auto bind_sampler=reinterpret_cast<BindSampler>(wglGetProcAddress("glBindSampler"));
 if(bind_sampler){glGetIntegerv(0x8919,&sampler);bind_sampler(0,0);}
 glPushAttrib(GL_ALL_ATTRIB_BITS);
 try{
  initialize();glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
  if(width!=viewport[2]||height!=viewport[3]){glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,0,0,viewport[2],viewport[3],0);width=viewport[2];height=viewport[3];}
  else glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,width,height);
  glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(0x8DB9);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_FALSE);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
  glUseProgram(shader_program);glUniform1i(glGetUniformLocation(shader_program,"Scene"),0);uniform(glGetUniformLocation(shader_program,"Strength"),std::isfinite(strength)?std::clamp(strength,0.f,2.5f):1.f,0,0,0);
  glBegin(GL_TRIANGLE_STRIP);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);glEnd();
 }catch(const std::exception& e){failure=e.what();}
 glPopAttrib();glUseProgram(program);glBindTexture(GL_TEXTURE_2D,bound);if(bind_sampler)bind_sampler(0,sampler);glActiveTexture(active);
}
void shutdown(){if(texture)glDeleteTextures(1,&texture);if(shader_program)glDeleteProgram(shader_program);texture=shader_program=0;width=height=0;failure.clear();}
}
