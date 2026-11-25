#pragma once
#include "client/render/assets.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <vector>
namespace client_gui::particles::weaver {
inline std::array<GLuint,11> textures{};
inline std::array<bool,11> attempted{};
inline GLuint sprite(int index){
 index=std::clamp(index,0,10);if(textures[index]||attempted[index])return textures[index];attempted[index]=true;
 const wchar_t* files[]={L"orbiznew.png",L"star.png",L"heart.png",L"dollar.png",L"snowflake.png",L"crown.png",L"lightning.png",L"line.png",L"point.png",L"rhombus.png",L"spark.png"};
 auto path=::weaver::assets::find(std::wstring(L"textures/weaver_particles/")+files[index]);if(path.empty())return 0;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);struct Scope{bool own;~Scope(){if(own)CoUninitialize();}}scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))||FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&converter))||FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return 0;
 UINT w=0,h=0;if(FAILED(converter->GetSize(&w,&h))||!w||!h||w>4096||h>4096)return 0;std::vector<unsigned char> pixels(size_t(w)*h*4);if(FAILED(converter->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data())))return 0;
 GLint binding=0,unpack=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(0x88EF,&unpack);
 using BindBuffer=void(APIENTRY*)(GLenum,GLuint);auto bind=(BindBuffer)wglGetProcAddress("glBindBuffer");if(bind)bind(0x88EC,0);else if(unpack)return 0;
 glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
 glGenTextures(1,&textures[index]);glBindTexture(GL_TEXTURE_2D,textures[index]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
 glBindTexture(GL_TEXTURE_2D,binding);glPopClientAttrib();if(bind)bind(0x88EC,unpack);return textures[index];
}
inline void release_textures(){for(auto& texture:textures){if(texture)glDeleteTextures(1,&texture);texture=0;}attempted.fill(false);}
}
