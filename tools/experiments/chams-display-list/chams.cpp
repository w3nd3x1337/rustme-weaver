#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/chams.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/color/themeUtil.hpp"
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum,GLuint);
typedef void(APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei,const GLuint*);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei,GLuint*);
typedef void(APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum,GLsizei,GLenum,const void*);
#include "backends/imgui_impl_opengl3_loader.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
namespace client_gui::chams {
namespace {
struct Draw {GLuint list{};std::array<double,16> model{},projection{};std::array<int,4> viewport{};GLdouble range[2]{};};
thread_local std::vector<Draw> draws;
thread_local bool actor=false;
thread_local GLint actor_depth=0;
thread_local std::array<double,16> actor_model{};
thread_local double actor_radius=0;
thread_local HGLRC actor_context=nullptr;
GLuint program=0;HGLRC context=nullptr;
std::atomic<unsigned> completed{0},recorded{0};
std::string failure;
using Uniform4=void(APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat,GLfloat);
Uniform4 uniform4=nullptr;
const char* vertex=R"GLSL(#version 130
out vec3 position;
void main(){position=gl_Vertex.xyz;gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex;})GLSL";
const char* fragment=R"GLSL(#version 130
uniform vec4 Tint;
uniform vec4 Params;
in vec3 position;out vec4 result;
void main(){
 vec3 color=Tint.rgb;
 if(Params.y>.5&&Params.y<1.5){float wave=.5+.5*sin(position.y*28.0+position.x*12.0-Params.x*4.0);color*=.45+.55*wave;}
 else if(Params.y>1.5){vec2 cell=floor(position.xy*vec2(15,22));float facet=fract(sin(dot(cell,vec2(12.9898,78.233)))*43758.5453);color=mix(color*.28,vec3(1),facet*.55);}
 result=vec4(color,Tint.a);
})GLSL";
GLuint compile(GLenum type,const char* source){
 GLuint shader=glCreateShader(type);if(!shader)throw std::runtime_error("Chams: shader allocation failed");
 glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
 if(!ok){char log[1024]{};glGetShaderInfoLog(shader,sizeof(log),nullptr,log);glDeleteShader(shader);throw std::runtime_error(log);}
 return shader;
}
void initialize(){
 if(program)return;
 uniform4=reinterpret_cast<Uniform4>(wglGetProcAddress("glUniform4f"));
 if(!glCreateShader||!glCreateProgram||!glUseProgram||!uniform4)throw std::runtime_error("Chams: required OpenGL API unavailable");
 GLuint vs=0,fs=0,p=0;
 try{
  vs=compile(GL_VERTEX_SHADER,vertex);fs=compile(GL_FRAGMENT_SHADER,fragment);p=glCreateProgram();
  glAttachShader(p,vs);glAttachShader(p,fs);glLinkProgram(p);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);
  if(!ok){char log[1024]{};glGetProgramInfoLog(p,sizeof(log),nullptr,log);throw std::runtime_error(log);}
  glDeleteShader(vs);glDeleteShader(fs);program=p;context=wglGetCurrentContext();
 }catch(...){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);if(p)glDeleteProgram(p);throw;}
}
struct State{
 GLint old_program=0,mode=0,active=0;
 State(){
  glGetIntegerv(GL_CURRENT_PROGRAM,&old_program);glGetIntegerv(GL_MATRIX_MODE,&mode);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
  glPushAttrib(GL_ALL_ATTRIB_BITS);glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
  glMatrixMode(GL_PROJECTION);glPushMatrix();glMatrixMode(GL_MODELVIEW);glPushMatrix();
 }
 ~State(){
  glMatrixMode(GL_MODELVIEW);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(mode);
  glUseProgram(old_program);glPopClientAttrib();glPopAttrib();glActiveTexture(active);
 }
};
}
void cancel(){actor=false;draws.clear();}
void capture(const std::array<double,16>& model,const std::array<double,16>&,const std::array<int,4>&,double w,double h,double d){
 actor=false;
 if(!enabled||failed.load()||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context)return;
 if(context&&context!=wglGetCurrentContext())return;
 if(!std::isfinite(w+h+d)||w<=0||h<=0||d<=0||w>4||h>4||d>4)return;
 glGetIntegerv(GL_MODELVIEW_STACK_DEPTH,&actor_depth);actor_model=model;actor_radius=std::max({w,h,d})+1.;
 actor_context=wglGetCurrentContext();actor=true;
}
void before_translation(){
 if(!actor)return;
 if(actor_context!=wglGetCurrentContext()){actor=false;return;}
 GLint depth=0;glGetIntegerv(GL_MODELVIEW_STACK_DEPTH,&depth);if(depth<actor_depth)actor=false;
}
void capture_list(unsigned list){
 if(!enabled||!actor||failed.load()||!list||draws.size()>=4096||actor_context!=wglGetCurrentContext())return;
 GLint mode=0,depth=0,compiling=0;glGetIntegerv(GL_MATRIX_MODE,&mode);glGetIntegerv(GL_MODELVIEW_STACK_DEPTH,&depth);glGetIntegerv(GL_LIST_INDEX,&compiling);
 if(mode!=GL_MODELVIEW||compiling||depth<actor_depth){actor=false;return;}
 Draw draw;draw.list=list;glGetDoublev(GL_MODELVIEW_MATRIX,draw.model.data());
 // A stale player scope cannot absorb calls at another object's position.
 double distance=0;for(int i=12;i<15;++i){double delta=draw.model[i]-actor_model[i];if(!std::isfinite(delta))return;distance+=delta*delta;}
 if(distance>actor_radius*actor_radius)return;
 glGetDoublev(GL_PROJECTION_MATRIX,draw.projection.data());
 if(std::abs(draw.projection[11]+1)>.01||std::abs(draw.projection[15])>.01)return;
 glGetIntegerv(GL_VIEWPORT,draw.viewport.data());glGetDoublev(GL_DEPTH_RANGE,draw.range);
 if(draw.viewport[2]<=0||draw.viewport[3]<=0||!glIsList(list))return;
 draws.push_back(draw);recorded.fetch_add(1,std::memory_order_relaxed);
}
void finish(){
 actor=false;
 if(draws.empty())return;
 auto pending=std::move(draws);draws.clear();
 if(!enabled||failed.load()||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context)return;
 if(context&&context!=wglGetCurrentContext())return;
 try{
  initialize();State state;
  glUseProgram(program);glDisable(GL_ALPHA_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_LIGHTING);glDisable(GL_FOG);
  if(through_walls)glDisable(GL_DEPTH_TEST);else{glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);}
  // Never write, copy, clear, force or restore the world's depth buffer.
  glDepthMask(GL_FALSE);glColorMask(1,1,1,1);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  auto tint=weaver::theme::p().accent;
  uniform4(glGetUniformLocation(program,"Tint"),tint.r,tint.g,tint.b,std::clamp(opacity,0.f,1.f));
  uniform4(glGetUniformLocation(program,"Params"),float(GetTickCount64()%1000000)*.001f*speed,float(style),0,0);
  for(const auto& draw:pending){
   if(!glIsList(draw.list))continue;
   glViewport(draw.viewport[0],draw.viewport[1],draw.viewport[2],draw.viewport[3]);glDepthRange(draw.range[0],draw.range[1]);
   glMatrixMode(GL_PROJECTION);glLoadMatrixd(draw.projection.data());glMatrixMode(GL_MODELVIEW);glLoadMatrixd(draw.model.data());
   glCallList(draw.list);completed.fetch_add(1,std::memory_order_relaxed);
  }
 }catch(const std::exception& e){failure=e.what();failed.store(true);cancel();}
}
void shutdown(){
 cancel();if(program&&context==wglGetCurrentContext())glDeleteProgram(program);
 program=0;context=nullptr;failure.clear();failed.store(false);completed.store(0);recorded.store(0);
}
unsigned passes(){return completed.load();}
unsigned captured(){return recorded.load();}
const std::string& error(){return failure;}
}
