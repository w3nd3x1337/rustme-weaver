#include "client/modules/visuals/hands.hpp"
#include "client/modules/visuals/handsShaders.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/color/themeUtil.hpp"
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum,GLuint);
typedef void(APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei,const GLuint*);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei,GLuint*);
typedef void(APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum,GLsizei,GLenum,const void*);
#include "backends/imgui_impl_opengl3_loader.h"
#include <gl/GL.h>
#include <array>
#include <chrono>
#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <atomic>
namespace client_gui::hands {
bool enabled=false,outline=true,glow=true,trail=false,hide_original=false;
int fill=0,trail_mode=0;
float trail_length=.55f,opacity=.8f,thickness=1.2f,radius=12,brightness=1.2f,energy_brightness=1.35f,energy_motion=1,energy_pulse=1;
namespace {
constexpr GLenum framebuffer=0x8D40,draw_binding=0x8CA6,read_binding=0x8CAA,read_target=0x8CA8,draw_target=0x8CA9,attachment=0x8CE0,complete=0x8CD5;
using Bind=void(APIENTRY*)(GLenum,GLuint);using Gen=void(APIENTRY*)(GLsizei,GLuint*);using Attach=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint,GLint);using Check=GLenum(APIENTRY*)(GLenum);using Uniform=void(APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat,GLfloat);
Bind bind_fb{};Gen gen_fb{},delete_fb{};Attach attach{};Check check{};Uniform uniform4{};
GLuint fbo{},mask_program{},blur_program{},composite_program{},trail_program{},energy_program{},copy_program{};
// scene, original hand color, hand depth, masked hand RGBA, temp, narrow, wide, blur temp, blurred scene, histories
std::array<GLuint,11> textures{};int width{},height{},history_index{};bool captured=false,valid=false,composed_this_frame=false;GLint captured_fb{};std::string failure;std::atomic<unsigned> completed{0};
auto last=std::chrono::steady_clock::now();
const char* vertex=R"GLSL(#version 130
out vec2 texCoord;void main(){gl_Position=gl_Vertex;texCoord=gl_MultiTexCoord0.xy;})GLSL";
const char* mask_source=R"GLSL(#version 130
uniform sampler2D Original;uniform sampler2D Depth;in vec2 texCoord;out vec4 fragColor;
void main(){float a=texture(Depth,texCoord).r<0.999999?1.0:0.0;fragColor=vec4(texture(Original,texCoord).rgb*a,a);})GLSL";
const char* copy_source=R"GLSL(#version 130
uniform sampler2D Source;in vec2 texCoord;out vec4 fragColor;void main(){fragColor=texture(Source,texCoord);})GLSL";
struct State {
 GLint program{},active{},draw{},read{},viewport[4]{},bindings[6]{},samplers[6]{};GLint mode{};
 State(){glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glGetIntegerv(draw_binding,&draw);glGetIntegerv(read_binding,&read);glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_MATRIX_MODE,&mode);glPushAttrib(GL_ALL_ATTRIB_BITS);for(int i=0;i<6;++i){glActiveTexture(GL_TEXTURE0+i);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bindings[i]);glGetIntegerv(GL_SAMPLER_BINDING,&samplers[i]);if(glBindSampler)glBindSampler(i,0);}glDisable(GL_ALPHA_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glColorMask(1,1,1,1);glDepthMask(GL_FALSE);}
 ~State(){bind_fb(draw_target,draw);bind_fb(read_target,read);glUseProgram(program);for(int i=0;i<6;++i){glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,bindings[i]);if(glBindSampler)glBindSampler(i,samplers[i]);}glActiveTexture(active);glPopAttrib();glMatrixMode(mode);}
};
GLuint compile(GLenum type,const char* src){GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char info[2048]{};glGetShaderInfoLog(s,sizeof(info),nullptr,info);glDeleteShader(s);throw std::runtime_error(info);}return s;}
GLuint program(const char* source){GLuint v=compile(GL_VERTEX_SHADER,vertex),f=0,p=0;try{f=compile(GL_FRAGMENT_SHADER,source);p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char info[2048]{};glGetProgramInfoLog(p,sizeof(info),nullptr,info);throw std::runtime_error(info);}glDeleteShader(v);glDeleteShader(f);return p;}catch(...){glDeleteShader(v);if(f)glDeleteShader(f);if(p)glDeleteProgram(p);throw;}}
void initialize(){if(mask_program)return;bind_fb=(Bind)wglGetProcAddress("glBindFramebuffer");gen_fb=(Gen)wglGetProcAddress("glGenFramebuffers");delete_fb=(Gen)wglGetProcAddress("glDeleteFramebuffers");attach=(Attach)wglGetProcAddress("glFramebufferTexture2D");check=(Check)wglGetProcAddress("glCheckFramebufferStatus");uniform4=(Uniform)wglGetProcAddress("glUniform4f");if(!bind_fb||!gen_fb||!delete_fb||!attach||!check||!uniform4)throw std::runtime_error("Hands: OpenGL framebuffer API unavailable");
 blur_program=program(shader::hands_blur);composite_program=program(shader::hands_composite);trail_program=program(shader::hands_trail);energy_program=program(shader::hands_energy);copy_program=program(copy_source);mask_program=program(mask_source);gen_fb(1,&fbo);}
void quad(){glBegin(GL_TRIANGLE_STRIP);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);glEnd();}
void target(int index){bind_fb(framebuffer,fbo);attach(framebuffer,attachment,GL_TEXTURE_2D,textures[index],0);glDrawBuffer(attachment);if(check(framebuffer)!=complete)throw std::runtime_error("Hands: incomplete framebuffer");glViewport(0,0,width,height);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);}
void texture(GLuint p,const char* name,int unit,int index){glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,textures[index]);glUniform1i(glGetUniformLocation(p,name),unit);}
void uniforms(GLuint p,float dt,float x=0,float y=0,float sigma=0){auto c=lunaris::theme::p().accent;int flags=(hide_original?1:0)|(outline?2:0)|(glow?4:0)|(trail?8:0)|(trail_mode==1?16:0);auto set=[&](const char* name,float a,float b,float c,float d){uniform4(glGetUniformLocation(p,name),a,b,c,d);};set("Frame",(float)width,(float)height,0,thickness);set("Params",brightness,(float)fill,(float)flags,opacity);set("Color",c.r,c.g,c.b,1);set("Theme",c.r,c.g,c.b,1);set("Pass",x,y,sigma,0);set("Time",(float)(GetTickCount64()%10000000)*.001f,dt,valid?1.f:0.f,trail_length);set("Energy",energy_brightness,energy_motion,energy_pulse,0);}
void allocate(int w,int h){if(w==width&&h==height&&textures[0])return;if(textures[0])glDeleteTextures((GLsizei)textures.size(),textures.data());textures.fill(0);width=w;height=h;valid=false;glGenTextures((GLsizei)textures.size(),textures.data());glActiveTexture(GL_TEXTURE0);for(int i=0;i<(int)textures.size();++i){glBindTexture(GL_TEXTURE_2D,textures[i]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);if(i==2){glTexParameteri(GL_TEXTURE_2D,0x884C,GL_NONE);glTexImage2D(GL_TEXTURE_2D,0,0x81A6,w,h,0,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);}else glTexImage2D(GL_TEXTURE_2D,0,0x881A,w,h,0,GL_RGBA,GL_FLOAT,nullptr);}glClearColor(0,0,0,0);for(int i:{9,10}){target(i);glClear(GL_COLOR_BUFFER_BIT);}}
void copy(int index,GLint source){bind_fb(read_target,source);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,textures[index]);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,width,height);}
void blur(int source,int destination,float x,float y,float sigma,float dt){target(destination);glUseProgram(blur_program);uniforms(blur_program,dt,x,y,sigma);texture(blur_program,"Source",0,source);quad();}
}
void capture(){captured=false;if(composed_this_frame||!enabled||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context||!failure.empty())return;try{initialize();State state;GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);if(viewport[0]||viewport[1]||viewport[2]<64||viewport[3]<64)return;RECT client{};if(GetClientRect(detail::game_window,&client)&&(viewport[2]!=client.right-client.left||viewport[3]!=client.bottom-client.top)){valid=false;return;}GLfloat proj[16]{};glGetFloatv(GL_PROJECTION_MATRIX,proj);if(std::abs(proj[11]+1)>.01f||std::abs(proj[15])>.01f)return;allocate(viewport[2],viewport[3]);captured_fb=state.draw;copy(0,captured_fb);captured=true;}catch(const std::exception& e){failure=e.what();}}
void composite(){if(!captured)return;captured=false;if(!enabled||!failure.empty())return;try{State state;if(state.draw!=captured_fb||state.viewport[2]!=width||state.viewport[3]!=height){valid=false;return;}auto now=std::chrono::steady_clock::now();float dt=std::chrono::duration<float>(now-last).count();if(dt>.25f)valid=false;dt=std::clamp(dt,0.f,.25f);last=now;copy(1,captured_fb);copy(2,captured_fb);target(3);glUseProgram(mask_program);texture(mask_program,"Original",0,1);texture(mask_program,"Depth",1,2);quad();float narrow=std::max(radius*.11f,.5f),wide=std::max(radius*.325f,1.f);blur(3,4,1,0,narrow,dt);blur(4,5,0,1,narrow,dt);blur(3,4,1,0,wide,dt);blur(4,6,0,1,wide,dt);int next=1-history_index;
 target(9+next);GLuint accumulation=trail_mode?energy_program:trail_program;glUseProgram(accumulation);uniforms(accumulation,dt);texture(accumulation,trail_mode?"History":"Hands",0,trail_mode?9+history_index:3);texture(accumulation,trail_mode?"Bloom":"History",1,trail_mode?6:9+history_index);quad();if(fill==1){blur(0,7,1,0,4.5f,dt);blur(7,8,0,1,4.5f,dt);}
 bind_fb(draw_target,captured_fb);glViewport(state.viewport[0],state.viewport[1],state.viewport[2],state.viewport[3]);glUseProgram(copy_program);texture(copy_program,"Source",0,0);quad();glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);glUseProgram(composite_program);uniforms(composite_program,dt);texture(composite_program,"Hands",0,3);texture(composite_program,"Bloom",1,5);texture(composite_program,"Scene",2,0);texture(composite_program,"SceneBlur",3,fill==1?8:0);texture(composite_program,"WideBloom",4,6);texture(composite_program,"Trail",5,9+next);quad();history_index=next;valid=true;composed_this_frame=true;++completed;
 }catch(const std::exception& e){failure=e.what();valid=false;}}
void end_frame(){captured=false;if(!composed_this_frame||!enabled)valid=false;composed_this_frame=false;}
void shutdown(){captured=false;valid=false;if(!bind_fb)return;if(textures[0])glDeleteTextures((GLsizei)textures.size(),textures.data());textures.fill(0);if(fbo)delete_fb(1,&fbo);fbo=0;for(auto* p:{&mask_program,&blur_program,&composite_program,&trail_program,&energy_program,&copy_program}){if(*p)glDeleteProgram(*p);*p=0;}width=height=0;failure.clear();}
const std::string& error(){return failure;}unsigned passes(){return completed.load();}
}
