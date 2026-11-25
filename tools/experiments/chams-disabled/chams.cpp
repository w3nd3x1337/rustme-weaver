#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/chams.hpp"
typedef void(APIENTRY *PFNGLBINDTEXTUREPROC)(GLenum,GLuint);
typedef void(APIENTRY *PFNGLDELETETEXTURESPROC)(GLsizei,const GLuint*);
typedef void(APIENTRY *PFNGLGENTEXTURESPROC)(GLsizei,GLuint*);
typedef void(APIENTRY *PFNGLDRAWELEMENTSPROC)(GLenum,GLsizei,GLenum,const void*);
#include "backends/imgui_impl_opengl3_loader.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <unordered_set>
namespace client_gui::chams {
namespace {
std::unordered_set<GLuint> captured;
unsigned draw_count=0;
std::string failure;
}
void inspect(std::uintptr_t entity,GLenum mode,GLsizei count,GLenum type,const void* indices,bool indexed){
 if(!entity||count<=0||draw_count>=24)return;
 HMODULE self{};GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&inspect),&self);
 wchar_t module[32768]{};GetModuleFileNameW(self,module,32768);
 auto folder=std::filesystem::path(module).parent_path()/L"model-capture";std::error_code ec;std::filesystem::create_directories(folder,ec);if(ec)return;
 std::ofstream out(folder/L"draws.txt",std::ios::app);
 GLint program=0;glGetIntegerv(GL_CURRENT_PROGRAM,&program);
 out<<"entity "<<entity<<" program "<<program<<" mode "<<mode<<" count "<<count<<" indexed "<<indexed<<"\n";
 ++draw_count;
 if(!captured.insert(program).second)return;
 using Attached=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,GLuint*);
 using Source=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,GLchar*);
 using Active=void(APIENTRY*)(GLuint,GLuint,GLsizei,GLsizei*,GLint*,GLenum*,GLchar*);
 using Attrib=void(APIENTRY*)(GLuint,GLenum,GLint*);
 using Pointer=void(APIENTRY*)(GLuint,GLenum,void**);
 using ReadBuffer=void(APIENTRY*)(GLenum,ptrdiff_t,ptrdiff_t,void*);
 using BufferParam=void(APIENTRY*)(GLenum,GLenum,GLint*);
 auto buffer_param=(BufferParam)wglGetProcAddress("glGetBufferParameteriv");
 auto attached=(Attached)wglGetProcAddress("glGetAttachedShaders");auto source=(Source)wglGetProcAddress("glGetShaderSource");
 auto active=(Active)wglGetProcAddress("glGetActiveAttrib");auto attrib=(Attrib)wglGetProcAddress("glGetVertexAttribiv");
 auto pointer=(Pointer)wglGetProcAddress("glGetVertexAttribPointerv");auto read_buffer=(ReadBuffer)wglGetProcAddress("glGetBufferSubData");
 if(program&&attached&&source){GLuint shaders[8]{};GLsizei size=0;attached(program,8,&size,shaders);
  for(int i=0;i<size;++i){GLint n=0;glGetShaderiv(shaders[i],0x8B88,&n);if(n<=0||n>1048576)continue;
   std::vector<char> code(n);source(shaders[i],n,nullptr,code.data());std::ofstream file(folder/("shader-"+std::to_string(program)+"-"+std::to_string(i)+".glsl"));file<<code.data();}}
 GLint attributes=0;glGetProgramiv(program,0x8B89,&attributes);
 for(int i=0;program&&active&&attrib&&pointer&&i<attributes;++i){
  char name[256]{};GLint size=0;GLenum kind=0;active(program,i,256,nullptr,&size,&kind,name);
  GLint location=glGetAttribLocation(program,name);if(location<0)continue;
  GLint buffer=0,stride=0,components=0,format=0;void* offset=nullptr;
  attrib(location,0x889F,&buffer);attrib(location,0x8624,&stride);attrib(location,0x8623,&components);attrib(location,0x8625,&format);pointer(location,0x8645,&offset);
  out<<"attribute "<<name<<" location "<<location<<" vbo "<<buffer<<" stride "<<stride<<" components "<<components<<" type "<<format<<" offset "<<uintptr_t(offset)<<"\n";
  if(buffer&&read_buffer&&buffer_param){GLint previous=0,bytes=0;glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previous);glBindBuffer(GL_ARRAY_BUFFER,buffer);buffer_param(GL_ARRAY_BUFFER,0x8764,&bytes);
   if(bytes>0&&bytes<=8*1024*1024){std::vector<char> data(bytes);read_buffer(GL_ARRAY_BUFFER,0,bytes,data.data());std::ofstream file(folder/("vbo-"+std::to_string(buffer)+".bin"),std::ios::binary);file.write(data.data(),bytes);}glBindBuffer(GL_ARRAY_BUFFER,previous);}
 }
}
bool begin(){return false;}
void end(){}
void shutdown(){}
unsigned passes(){return draw_count;}
const std::string& error(){return failure;}
}
