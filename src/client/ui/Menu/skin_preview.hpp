#pragma once
GLuint skin_preview_texture{};
float skin_preview_aspect=1;
bool skin_preview_attempted=false;
std::string skin_preview_key;
void load_skin_preview(const std::wstring& relative) {
 if(skin_preview_attempted)return;
 skin_preview_attempted=true;
 namespace sk=client_gui::native_skins;
 int wi=std::clamp(sk::weapon,0,int(sk::catalog.size()-1));auto& w=sk::catalog[wi];int vi=std::clamp(sk::selected[wi],0,int(w.variants.size()-1));auto* record=client_gui::skin_bundle::find(w.name,w.variants[vi]);if(!record)return;auto bytes=client_gui::skin_bundle::icon(*record);if(!bytes)return;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 struct Scope{bool own;~Scope(){if(own)CoUninitialize();}} scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;
 ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICStream> stream;
 ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
 FAILED(factory->CreateStream(&stream))||FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data),DWORD(bytes.size)))||FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder))||
 FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&converter))||
 FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return;
 UINT width=0,height=0;
 if(FAILED(converter->GetSize(&width,&height))||!width||!height||width>4096||height>4096)return;
 std::vector<unsigned char> pixels(size_t(width)*height*4);
 if(FAILED(converter->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data())))return;
 GLint buffer=0;glGetIntegerv(0x88EF,&buffer);
 using BindBuffer=void(APIENTRY*)(GLenum,GLuint);
 auto bind=(BindBuffer)wglGetProcAddress("glBindBuffer");if(bind)bind(0x88EC,0);
 glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
 glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
 glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
 upload(skin_preview_texture,width,height,pixels.data());
 GLint old=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);glBindTexture(GL_TEXTURE_2D,skin_preview_texture);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
 glBindTexture(GL_TEXTURE_2D,old);glPopClientAttrib();if(bind)bind(0x88EC,buffer);
 skin_preview_aspect=float(width)/height;
}
void draw_skin_preview(float x,float y,float dpi){
 namespace sk=client_gui::native_skins;
 int weapon=std::clamp(sk::weapon,0,int(sk::catalog.size()-1));auto& item=sk::catalog[weapon];int selected=std::clamp(sk::selected[weapon],0,int(item.variants.size()-1));
 auto key=item.name+"_"+item.variants[selected];
 if(skin_preview_key!=key){if(skin_preview_texture)glDeleteTextures(1,&skin_preview_texture);skin_preview_texture=0;skin_preview_attempted=false;skin_preview_key=key;}
 auto relative=std::string("skins/icons/")+key+".png";load_skin_preview(std::wstring(relative.begin(),relative.end()));
 auto* draw=ImGui::GetWindowDrawList();ImVec2 a{x,y},b{x+220*dpi,y+260*dpi};
 draw->AddRectFilled(a,b,IM_COL32(22,22,22,255));
 const int border[]={22,60,40,40,40,60,22};for(int n=0;n<=6;++n){float o=std::round(n*dpi);draw->AddRect({a.x-o,a.y-o},{b.x+o,b.y+o},IM_COL32(border[n],border[n],border[n],255),0,0,std::max(1.f,std::round(dpi)));}
 auto c=weaver::theme::p().accent.u32();draw->AddRectFilledMultiColor({x+1,y+1},{b.x-1,y+3*dpi},c,IM_COL32(40,40,40,255),IM_COL32(40,40,40,255),c);
 if(skin_preview_texture){float w=190*dpi,h=w/skin_preview_aspect;if(h>190*dpi){h=190*dpi;w=h*skin_preview_aspect;}ImVec2 lo{x+(220*dpi-w)/2,y+15*dpi+(190*dpi-h)/2};draw->AddImage(static_cast<ImTextureID>(skin_preview_texture),lo,{lo.x+w,lo.y+h});}
 else draw->AddText({x+14*dpi,y+88*dpi},IM_COL32(190,190,190,255),"Нет готовой иконки");
 draw->AddText({x+12*dpi,y+215*dpi},IM_COL32(220,220,220,255),item.name.c_str());
 draw->AddText({x+12*dpi,y+237*dpi},c,selected?item.variants[selected].c_str():"Стандартный");
}
