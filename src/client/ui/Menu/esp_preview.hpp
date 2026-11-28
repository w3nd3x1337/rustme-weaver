#pragma once

// Included inside skeet_native's anonymous namespace; owns only UI resources.
GLuint preview_texture{};
float preview_aspect=0.61f;
bool preview_attempted{};
void load_preview_texture() {
 if(preview_attempted)return;
 preview_attempted=true;
 auto path=weaver::assets::find(L"textures/esp_preview.png");if(path.empty())return;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
 struct Scope{bool own;~Scope(){if(own)CoUninitialize();}} scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;
 ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;
 ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
 FAILED(factory->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))||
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
 upload(preview_texture,width,height,pixels.data());
 GLint old=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);glBindTexture(GL_TEXTURE_2D,preview_texture);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
 glBindTexture(GL_TEXTURE_2D,old);glPopClientAttrib();if(bind)bind(0x88EC,buffer);
 preview_aspect=float(width)/height;
}
void draw_esp_preview(float x,float y,float dpi) {
 using namespace client_gui::detail;
 load_preview_texture();
 auto* draw=ImGui::GetWindowDrawList();
 float width=220*dpi,height=422*dpi;
 float pictureHeight=260*dpi,pictureWidth=pictureHeight*preview_aspect;
 ImVec2 lo{x+(width-pictureWidth)*.5f,y+83*dpi},hi{lo.x+pictureWidth,lo.y+pictureHeight};
 if(preview_texture)draw->AddImage(static_cast<ImTextureID>(preview_texture),lo,hi);
 ImU32 color=weaver::theme::p().accent.withAlpha(esp_color[3]).u32();
 ImU32 outline=IM_COL32(0,0,0,int(esp_color[3]*220));
 auto line=[&](ImVec2 p,ImVec2 q){draw->AddLine(p,q,outline,line_width+2);draw->AddLine(p,q,color,line_width);};
 if(esp_lines){
  if(box_style==1&&esp_corners){
   for(int row=0;row<2;++row)for(int col=0;col<2;++col){
    ImVec2 p{col?hi.x:lo.x,row?hi.y:lo.y};
    line(p,{p.x+(col?-1:1)*pictureWidth*.25f,p.y});
    line(p,{p.x,p.y+(row?-1:1)*pictureHeight*.25f});
   }
  }else{
   draw->AddRect(lo,hi,outline,0,0,line_width+2);draw->AddRect(lo,hi,color,0,0,line_width);
   if(box_style==0){
    ImVec2 backLo{lo.x+12*dpi,lo.y-8*dpi},backHi{hi.x+12*dpi,hi.y-8*dpi};
    draw->AddRect(backLo,backHi,color,0,0,line_width);
    line(lo,backLo);line(hi,backHi);line({hi.x,lo.y},{backHi.x,backLo.y});line({lo.x,hi.y},{backLo.x,backHi.y});
   }
  }
 }
 auto label=[&](const char* text,float top){
  ImFont* font=esp_font?esp_font:regular;if(!font)return;
  float s=font->FontSize/14.f,pad=4*s,h=20*s;
  auto size=font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text);
  ImVec2 min{std::floor(x+width*.5f-size.x*.5f-pad),std::floor(top)};
  draw->AddRectFilled(min,{min.x+std::ceil(size.x+pad*2),min.y+h},IM_COL32(0,0,0,int(esp_color[3]*120)));
  float glyphTop=FLT_MAX,glyphBottom=-FLT_MAX;
  for(const char* p=text;*p;){
   unsigned cp=0;int count=ImTextCharFromUtf8(&cp,p,nullptr);if(count<=0)break;p+=count;
   if(auto* g=font->FindGlyph(static_cast<ImWchar>(cp));g&&g->Visible){glyphTop=std::min(glyphTop,g->Y0);glyphBottom=std::max(glyphBottom,g->Y1);}
  }
  draw->AddText(font,font->FontSize,{min.x+pad,std::floor(min.y+(h-(glyphBottom-glyphTop))*.5f-glyphTop)},IM_COL32(245,245,245,int(esp_color[3]*255)),text);
 };
 float tagScale=esp_font?esp_font->FontSize/14.f:dpi;
 if(esp_tags){label("Player",lo.y-19*tagScale);label("212m",hi.y+4);}
 if(esp_tags)label(client_gui::items::display_name("bolt_rifle").c_str(),lo.y-44*tagScale);
 if(esp_tags&&esp_item_icon){
  float bottom=lo.y-48*tagScale;
  if(const auto* icon=client_gui::items::find("bolt_rifle")){
   float size=std::min(esp_icon_size,48*dpi);
   draw->AddImage(static_cast<ImTextureID>(icon->atlas),{x+width*.5f-size*.5f,bottom-size},{x+width*.5f+size*.5f,bottom},{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(255,255,255,int(esp_color[3]*255)));
  }
 }
}
