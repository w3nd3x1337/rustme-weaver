#include "client/modules/visuals/ambience.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/render/assets.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace client_gui::ambience {
bool enabled=false;int preset=0,time_preset=0;float brightness=1,rotation=0;
std::atomic<bool> time_ready{false};
std::int64_t selected_time(int mode) noexcept{switch(mode){case 1:return 6000;case 2:return 12000;case 3:return 18000;default:return -1;}}
namespace {
std::array<GLuint,6> textures{};int loaded=-1,attempted=-1;bool drawn=false;std::string failure;
const wchar_t* modes[]{L"pink",L"disaster",L"tornado",L"mist"};
const wchar_t* faces[]{L"down",L"up",L"north",L"south",L"east",L"west"};
void load(int mode){
 if(loaded==mode)return;
 if(attempted==mode&&!failure.empty())throw std::runtime_error(failure);
 attempted=mode;failure.clear();glDeleteTextures(6,textures.data());textures={};loaded=-1;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 struct ComScope{bool owned;~ComScope(){if(owned)CoUninitialize();}} scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;ComPtr<IWICImagingFactory> factory;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))))throw std::runtime_error("WIC initialization failed");
 glGenTextures(6,textures.data());
 for(int i=0;i<6;++i){
  auto path=weaver::assets::find(std::wstring(L"skybox/")+modes[mode]+L"/"+faces[i]+L".png");
  ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
  if(path.empty()||FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))||FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&converter))||FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))throw std::runtime_error("Sky PNG decoding failed");
  UINT w=0,h=0;if(FAILED(converter->GetSize(&w,&h))||!w||!h||w>4096||h>4096)throw std::runtime_error("Invalid sky PNG dimensions");
  std::vector<unsigned char> pixels(static_cast<size_t>(w)*h*4);
  if(FAILED(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(pixels.size()),pixels.data())))throw std::runtime_error("Sky PNG pixels failed");
  glBindTexture(GL_TEXTURE_2D,textures[i]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
 }
 loaded=mode;
}
void vertex(int face,float u,float v){float a=(2*u-1)*100,b=(2*v-1)*100;glTexCoord2f(u,v);switch(face){case 0:glVertex3f(a,-100,b);break;case 1:glVertex3f(a,100,-b);break;case 2:glVertex3f(a,-b,-100);break;case 3:glVertex3f(-a,-b,100);break;case 4:glVertex3f(100,-b,a);break;default:glVertex3f(-100,-b,-a);}}
}
const std::string& error(){return failure;}
void next_frame(){drawn=false;}
void draw(){
 if(drawn||!enabled||preset==4||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context)return;
 std::array<double,16> projection{},view{};glGetDoublev(GL_PROJECTION_MATRIX,projection.data());glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
 if(std::abs(projection[11]+1)>.01||std::abs(projection[15])>.01)return;
 for(double n:view)if(!std::isfinite(n))return;
 GLint matrix_mode{},active=0x84C0,program=0,unpack=0,sampler=0;glGetIntegerv(GL_MATRIX_MODE,&matrix_mode);
 using Active=void(APIENTRY*)(GLenum);using Use=void(APIENTRY*)(GLuint);using Buffer=void(APIENTRY*)(GLenum,GLuint);using Sampler=void(APIENTRY*)(GLuint,GLuint);
 auto active_texture=reinterpret_cast<Active>(wglGetProcAddress("glActiveTexture"));auto use_program=reinterpret_cast<Use>(wglGetProcAddress("glUseProgram"));auto buffer=reinterpret_cast<Buffer>(wglGetProcAddress("glBindBuffer"));auto bind_sampler=reinterpret_cast<Sampler>(wglGetProcAddress("glBindSampler"));
 if(active_texture)glGetIntegerv(0x84E0,&active);if(use_program)glGetIntegerv(0x8B8D,&program);if(buffer)glGetIntegerv(0x88EF,&unpack);
 glPushAttrib(GL_ALL_ATTRIB_BITS);glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
 if(active_texture){active_texture(0x84C1);glDisable(GL_TEXTURE_2D);active_texture(0x84C0);}
 if(bind_sampler){glGetIntegerv(0x8919,&sampler);bind_sampler(0,0);}if(buffer)buffer(0x88EC,0);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
 try{
  load(std::clamp(preset,0,3));if(use_program)use_program(0);
  glDisable(GL_FOG);glDisable(GL_LIGHTING);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);glDepthRange(1,1);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
  float light=std::isfinite(brightness)?std::clamp(brightness,.2f,1.5f):1;glColor4f(light,light,light,1);
  view[12]=view[13]=view[14]=0;
  glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadMatrixd(view.data());glRotatef(std::isfinite(rotation)?rotation:0,0,1,0);
  for(int i=0;i<6;++i){glBindTexture(GL_TEXTURE_2D,textures[i]);glBegin(GL_QUADS);vertex(i,0,0);vertex(i,0,1);vertex(i,1,1);vertex(i,1,0);glEnd();}
  glPopMatrix();drawn=true;
 }catch(const std::exception& e){failure=e.what();}
 glPopClientAttrib();glPopAttrib();if(buffer)buffer(0x88EC,unpack);if(bind_sampler)bind_sampler(0,sampler);if(use_program)use_program(program);if(active_texture)active_texture(active);glMatrixMode(matrix_mode);
}
void shutdown(){glDeleteTextures(6,textures.data());textures={};loaded=attempted=-1;drawn=false;failure.clear();}
}
