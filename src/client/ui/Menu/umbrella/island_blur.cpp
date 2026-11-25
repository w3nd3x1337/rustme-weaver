#include "island_blur.hpp"
#include "client/ui/Menu/guiState.hpp"
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum,GLuint);
typedef void(APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei,const GLuint*);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei,GLuint*);
typedef void(APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum,GLsizei,GLenum,const void*);
#include "backends/imgui_impl_opengl3_loader.h"
#include <array>
#include <algorithm>
#include <stdexcept>
#include <cmath>
namespace client_gui::island_blur { namespace {
constexpr GLenum drawTarget=0x8CA9,readTarget=0x8CA8,framebuffer=0x8D40,colorAttachment=0x8CE0;
using Bind=void(APIENTRY*)(GLenum,GLuint);using Gen=void(APIENTRY*)(GLsizei,GLuint*);
using Attach=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint,GLint);using Check=GLenum(APIENTRY*)(GLenum);
using Uniform4=void(APIENTRY*)(GLint,float,float,float,float);
Bind bindFramebuffer{};Gen genFramebuffer{},deleteFramebuffer{};Attach attach{};Check check{};Uniform4 uniform4{};
std::array<GLuint,7> textures{};GLuint fbo=0,program=0;int width=0,height=0;
bool requested=false,valid=false,failed=false,softRequested=false;float strength=10,softStrength=3,menuStrength=0;
GLint sourceLocation=-1,stepLocation=-1;std::array<GLint,16> kernelLocations{};
const char* vertex=R"GLSL(#version 130
out vec2 uv;void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;})GLSL";
const char* fragment=R"GLSL(#version 130
uniform sampler2D Source;uniform vec4 Step;uniform vec4 Kernel[16];in vec2 uv;out vec4 color;
void main(){vec3 sum=texture(Source,uv).rgb*Step.z;
for(int i=0;i<16;++i){vec2 offset=Kernel[i].x*Step.xy;sum+=(texture(Source,uv+offset).rgb+texture(Source,uv-offset).rgb)*Kernel[i].y;}
color=vec4(sum,1);})GLSL";
GLuint shader(GLenum type,const char* source){GLuint id=glCreateShader(type);glShaderSource(id,1,&source,nullptr);glCompileShader(id);GLint ok=0;glGetShaderiv(id,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(id);throw std::runtime_error("Island blur shader failed");}return id;}
void initialize(){
 if(program)return;
 bindFramebuffer=(Bind)wglGetProcAddress("glBindFramebuffer");genFramebuffer=(Gen)wglGetProcAddress("glGenFramebuffers");deleteFramebuffer=(Gen)wglGetProcAddress("glDeleteFramebuffers");attach=(Attach)wglGetProcAddress("glFramebufferTexture2D");check=(Check)wglGetProcAddress("glCheckFramebufferStatus");uniform4=(Uniform4)wglGetProcAddress("glUniform4f");
 if(!bindFramebuffer||!genFramebuffer||!deleteFramebuffer||!attach||!check||!uniform4)throw std::runtime_error("Island blur framebuffer unavailable");
 GLuint v=shader(GL_VERTEX_SHADER,vertex),f=0;
 try{f=shader(GL_FRAGMENT_SHADER,fragment);program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)throw std::runtime_error("Island blur program failed");genFramebuffer(1,&fbo);}
 catch(...){glDeleteShader(v);if(f)glDeleteShader(f);if(program)glDeleteProgram(program);program=0;throw;}
 glDeleteShader(v);glDeleteShader(f);
 sourceLocation=glGetUniformLocation(program,"Source");stepLocation=glGetUniformLocation(program,"Step");
 for(int i=0;i<16;++i){auto name=std::string("Kernel[")+std::to_string(i)+"]";kernelLocations[i]=glGetUniformLocation(program,name.c_str());}
}
struct State {
 GLint active{},binding{},sampler{},prog{},draw{},read{},unpack{};
 State(){glGetIntegerv(GL_CURRENT_PROGRAM,&prog);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glGetIntegerv(0x8CA6,&draw);glGetIntegerv(0x8CAA,&read);glGetIntegerv(0x88EF,&unpack);glPushAttrib(GL_ALL_ATTRIB_BITS);
  glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(GL_SAMPLER_BINDING,&sampler);if(glBindSampler)glBindSampler(0,0);glBindBuffer(0x88EC,0);
  glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(0x8DB9);glColorMask(1,1,1,1);glDepthMask(GL_FALSE);
 }
 ~State(){bindFramebuffer(drawTarget,draw);bindFramebuffer(readTarget,read);glUseProgram(prog);glBindTexture(GL_TEXTURE_2D,binding);if(glBindSampler)glBindSampler(0,sampler);glBindBuffer(0x88EC,unpack);glActiveTexture(active);glPopAttrib();}
};
void allocate(int w,int h){if(width==w&&height==h)return;width=w;height=h;
 for(auto texture:textures){glBindTexture(GL_TEXTURE_2D,texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);}
}
void pass(int source,int target,float x,float y,float amount){
 bindFramebuffer(framebuffer,fbo);attach(framebuffer,colorAttachment,GL_TEXTURE_2D,textures[target],0);glDrawBuffer(colorAttachment);if(check(framebuffer)!=0x8CD5)throw std::runtime_error("Island blur incomplete framebuffer");
 glViewport(0,0,width,height);glUseProgram(program);glBindTexture(GL_TEXTURE_2D,textures[source]);glUniform1i(sourceLocation,0);
 float sigma=std::clamp(amount*.5f,.35f,12.f);std::array<float,33> weights{};float total=0;
 for(int i=0;i<=32;++i){weights[i]=std::exp(-float(i*i)/(2*sigma*sigma));total+=weights[i]*(i?2:1);}
 uniform4(stepLocation,x,y,weights[0]/total,0);
 for(int i=0;i<16;++i){int a=2*i+1,b=a+1;float weight=weights[a]+weights[b];float offset=weight>0?(a*weights[a]+b*weights[b])/weight:float(a);uniform4(kernelLocations[i],offset,weight/total,0,0);}
 glBegin(GL_TRIANGLE_STRIP);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);glEnd();
}
void prepare_menu(const ImDrawList*,const ImDrawCmd*) {
 if(failed||menuStrength<=0)return;
 try{initialize();State state;GLint viewport[4]{},buffer=0;glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_DRAW_BUFFER,&buffer);if(viewport[2]<1||viewport[3]<1)return;
  allocate(viewport[2],viewport[3]);bindFramebuffer(readTarget,state.draw);glReadBuffer(buffer);glBindTexture(GL_TEXTURE_2D,textures[0]);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
  pass(0,5,1.f/width,0,menuStrength);pass(5,6,0,1.f/height,menuStrength);valid=true;
 }catch(...){failed=true;}
}
}
void begin_frame(){requested=softRequested=false;strength=softStrength=menuStrength=0;}
bool ready(){return valid&&!failed;}
void capture_before(ImDrawList* draw){
 draw->AddCallback([](const ImDrawList*,const ImDrawCmd*){prepare();},nullptr);
 draw->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
}
void panel(ImDrawList* draw,ImVec2 lo,ImVec2 hi,float radius,float amount){
 if(failed){draw->AddRectFilled(lo,hi,IM_COL32(20,20,23,230),radius);return;}
 if(!textures[0])glGenTextures((GLsizei)textures.size(),textures.data());requested=true;bool soft=amount<=4.f;if(soft){softRequested=true;softStrength=std::max(softStrength,amount);}else strength=std::max(strength,amount);
 ImVec2 screen=ImGui::GetIO().DisplaySize;if(screen.x<=0||screen.y<=0)return;
 draw->AddImageRounded(static_cast<ImTextureID>(textures[soft?4:2]),lo,hi,ImVec2(lo.x/screen.x,1-lo.y/screen.y),ImVec2(hi.x/screen.x,1-hi.y/screen.y),IM_COL32_WHITE,radius);
}
void background(ImDrawList* draw,float amount){
 if(!draw||failed||!std::isfinite(amount)||amount<=0)return;
 if(!textures[0])glGenTextures((GLsizei)textures.size(),textures.data());
 menuStrength=std::max(menuStrength,std::clamp(amount,0.f,24.f));
 draw->AddCallback(prepare_menu,nullptr);draw->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
 auto screen=ImGui::GetIO().DisplaySize;
 draw->AddImage(static_cast<ImTextureID>(textures[6]),ImVec2(0,0),screen,ImVec2(0,1),ImVec2(1,0));
}
void prepare(){if(!requested||failed)return;valid=false;
 try{initialize();State state;GLint viewport[4]{},buffer=0;glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_DRAW_BUFFER,&buffer);if(viewport[2]<1||viewport[3]<1)return;
  allocate(viewport[2],viewport[3]);bindFramebuffer(readTarget,state.draw);glReadBuffer(buffer);glBindTexture(GL_TEXTURE_2D,textures[0]);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
  if(strength>0){pass(0,1,1.f/width,0,strength);pass(1,2,0,1.f/height,strength);}
  if(softRequested){pass(0,3,1.f/width,0,softStrength);pass(3,4,0,1.f/height,softStrength);}valid=true;
 }catch(...){failed=true;}
}
void release(){if(textures[0])glDeleteTextures((GLsizei)textures.size(),textures.data());textures.fill(0);if(fbo&&deleteFramebuffer)deleteFramebuffer(1,&fbo);if(program)glDeleteProgram(program);fbo=program=0;width=height=0;requested=valid=failed=false;}
}
