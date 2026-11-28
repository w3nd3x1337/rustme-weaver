#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/render/renderer.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/render/assets.hpp"
#include "util/color/themeUtil.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <cmath>
#include <algorithm>
namespace client_gui {
namespace {
GLuint arrow_texture{};bool texture_attempted=false;
bool load_arrow(){if(arrow_texture)return true;if(texture_attempted)return false;texture_attempted=true;
 auto path=weaver::assets::find(L"textures/arrow.png");if(path.empty())return false;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);struct CoScope{bool own;~CoScope(){if(own)CoUninitialize();}} scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))||FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&converter))||FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
 UINT w=0,h=0;if(FAILED(converter->GetSize(&w,&h))||!w||!h||w>4096||h>4096)return false;std::vector<unsigned char> rgba((size_t)w*h*4);if(FAILED(converter->CopyPixels(nullptr,w*4,(UINT)rgba.size(),rgba.data())))return false;
 GLint binding=0,unpack=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(0x88EF,&unpack);using BindBuffer=void(APIENTRY*)(GLenum,GLuint);auto bind_buffer=(BindBuffer)wglGetProcAddress("glBindBuffer");if(bind_buffer)bind_buffer(0x88EC,0);
 glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);glGenTextures(1,&arrow_texture);glBindTexture(GL_TEXTURE_2D,arrow_texture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());glBindTexture(GL_TEXTURE_2D,binding);glPopClientAttrib();if(bind_buffer)bind_buffer(0x88EC,unpack);return arrow_texture!=0;
}
}
void release_arrow_texture(){if(arrow_texture)glDeleteTextures(1,&arrow_texture);arrow_texture=0;texture_attempted=false;}
bool arrow_texture_ready(){return arrow_texture!=0;}
ArrowTarget world_direction(const std::array<double,16>& matrix,double x,double z) {
 double length=std::hypot(matrix[0],matrix[8]);if(!std::isfinite(length)||length<.00001)return {};double rx=matrix[0]/length,rz=matrix[8]/length;return {static_cast<float>(rx*x+rz*z),static_cast<float>(-rz*x+rx*z)};
}
bool tracer_endpoint(const ArrowTarget& target,ImVec2 display,ImVec2& end){if(display.x<=16||display.y<=16)return false;if(target.projected&&std::isfinite(target.screen_x)&&std::isfinite(target.screen_y)){end={target.screen_x,target.screen_y};return true;}float length=std::hypot(target.x,target.z);if(!std::isfinite(length)||length<.001f)return false;float dx=target.x/length,dy=target.z/length;float k=std::min(std::abs(dx)>.00001f?(display.x*.5f-8)/std::abs(dx):1e30f,std::abs(dy)>.00001f?(display.y*.5f-8)/std::abs(dy):1e30f);end={display.x*.5f+dx*k,display.y*.5f+dy*k};return true;}
unsigned draw_arrows(const std::vector<ArrowTarget>& targets) {
 const ImU32 blue=weaver::theme::p().accent.u32();
 using namespace detail;if(!arrows)return 0;ImVec2 display=ImGui::GetIO().DisplaySize,center{display.x/2,display.y/2};float radius=std::min(arrow_radius,std::min(display.x,display.y)/2-arrow_size*1.4f-4);if(arrow_mode==0&&(radius<1||!load_arrow()))return 0;auto* draw=client_gui::draw_layer(client_gui::Layer::Arrows);unsigned count=0;
 for(const auto& target:targets){if(arrow_mode==1){ImVec2 end;if(tracer_endpoint(target,display,end)){draw->AddLine(center,end,blue,tracer_width);++count;}continue;}float length=std::hypot(target.x,target.z);if(!std::isfinite(length)||length<.001f)continue;ImVec2 forward{target.x/length,target.z/length},right{-forward.y,forward.x},origin{center.x+forward.x*radius,center.y+forward.y*radius};float half=arrow_size*1.4f;auto corner=[&](float x,float y){return ImVec2{origin.x+right.x*x-forward.x*y,origin.y+right.y*x-forward.y*y};};draw->AddImageQuad((ImTextureID)(uintptr_t)arrow_texture,corner(-half,-half),corner(half,-half),corner(half,half),corner(-half,half),{0,0},{1,0},{1,1},{0,1},blue);++count;}
 return count;
}
}
