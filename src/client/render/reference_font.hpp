#pragma once
#include "imgui.h"
#include "client/render/assets.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <vector>
#include <string>

namespace client_gui::reference_font {
#pragma pack(push,1)
struct Glyph {uint32_t cp;int16_t x,y,w,h;float advance;uint32_t offset;};
#pragma pack(pop)
static_assert(sizeof(Glyph)==20);
inline ImFont* font{};
inline std::vector<Glyph> glyphs;
inline std::vector<int> rects;
inline std::vector<unsigned char> alpha;
inline float ascent{},descent{};
inline ImFont* load(ImGuiIO& io,float size) {
    font=nullptr;glyphs.clear();rects.clear();alpha.clear();
    auto path=weaver::assets::find(L"fonts/sf_pro_26_3/sf_regular.raster");
    if(path.empty())return nullptr;
    std::ifstream file(std::filesystem::path(path),std::ios::binary);if(!file)return nullptr;
    char magic[8]{};uint32_t variants=0;
    if(!file.read(magic,8)||std::memcmp(magic,"SF26FONT",8)||!file.read(reinterpret_cast<char*>(&variants),4)||variants>64)return nullptr;
    unsigned target=static_cast<unsigned>(std::clamp(std::round(size),10.f,40.f));
    for(unsigned i=0;i<variants;++i){
        uint32_t px=0,count=0,bytes=0;float a=0,d=0;
        file.read(reinterpret_cast<char*>(&px),4);file.read(reinterpret_cast<char*>(&count),4);file.read(reinterpret_cast<char*>(&bytes),4);
        file.read(reinterpret_cast<char*>(&a),4);file.read(reinterpret_cast<char*>(&d),4);
        if(!file||count>4096||bytes>16*1024*1024)return nullptr;
        if(px!=target){file.seekg(static_cast<std::streamoff>(count)*sizeof(Glyph)+bytes,std::ios::cur);continue;}
        glyphs.resize(count);alpha.resize(bytes);
        if(!file.read(reinterpret_cast<char*>(glyphs.data()),count*sizeof(Glyph))||!file.read(reinterpret_cast<char*>(alpha.data()),bytes))return nullptr;
        ascent=a;descent=d;break;
    }
    if(glyphs.empty())return nullptr;
    static const ImWchar empty_range[]{1,1,0};
    ImFontConfig config;config.SizePixels=static_cast<float>(target);config.GlyphRanges=empty_range;
    config.OversampleH=1;config.OversampleV=1;config.PixelSnapH=false;
    std::strncpy(config.Name,"SF Pro Regular / 26.3",sizeof(config.Name)-1);
    font=io.Fonts->AddFontDefault(&config);if(!font)return nullptr;
    for(const auto& glyph:glyphs){
        if(glyph.w<0||glyph.h<0||glyph.offset+static_cast<uint64_t>(glyph.w)*glyph.h>alpha.size())return nullptr;
        rects.push_back(io.Fonts->AddCustomRectFontGlyph(font,static_cast<ImWchar>(glyph.cp),std::max(1,static_cast<int>(glyph.w)),std::max(1,static_cast<int>(glyph.h)),glyph.advance,{static_cast<float>(glyph.x),static_cast<float>(glyph.y)}));
    }
    return font;
}
inline void bake(ImGuiIO& io) {
    if(!font)return;unsigned char* tex=nullptr;int width=0,height=0;io.Fonts->GetTexDataAsAlpha8(&tex,&width,&height);
    if(!tex)return;
    for(size_t i=0;i<glyphs.size();++i){
        const auto& glyph=glyphs[i];const auto* rect=io.Fonts->GetCustomRectByIndex(rects[i]);
        if(!rect||!rect->IsPacked())continue;
        if(!glyph.w||!glyph.h){tex[static_cast<size_t>(rect->Y)*width+rect->X]=0;continue;}
        for(int y=0;y<glyph.h;++y)std::memcpy(tex+static_cast<size_t>(rect->Y+y)*width+rect->X,alpha.data()+glyph.offset+static_cast<size_t>(y)*glyph.w,glyph.w);
    }
    font->Ascent=ascent;font->Descent=descent;
}
}
