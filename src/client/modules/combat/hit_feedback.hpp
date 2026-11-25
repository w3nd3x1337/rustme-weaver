#pragma once
#include <windows.h>
#include <string>
#include <atomic>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "client/render/assets.hpp"
namespace client_gui::hit_feedback {
inline bool sound_enabled=false,marker_enabled=false;
inline int sound=0;
inline float volume=70;
inline std::atomic<bool> source_ready{false};inline std::atomic<unsigned> played{0};
inline std::atomic<unsigned> events{0},play_failures{0};
struct EventCursor {
 bool primed=false;uint64_t stamp=0;
 bool observe(uint64_t begin,uint64_t end){
  if(end<begin||end-begin>2000000000ULL)return false;
  if(!primed){primed=true;stamp=begin;return false;}
  bool fresh=begin>stamp;stamp=begin;return fresh;
 }
 void reset(){primed=false;stamp=0;}
};
inline const wchar_t* sounds[]{L"sparkle.wav",L"phonk.wav",L"arena_switch_press_02.wav",L"cock.wav",L"azusa_nakano_nyan.wav",L"popue.wav"};
inline constexpr int sound_count=sizeof(sounds)/sizeof(sounds[0]);
inline bool adjust_volume(std::vector<unsigned char>& wav,float percent){
 if(wav.size()<12||std::memcmp(wav.data(),"RIFF",4)||std::memcmp(wav.data()+8,"WAVE",4))return false;
 auto u16=[&](size_t p){return unsigned(wav[p])|(unsigned(wav[p+1])<<8);};
 auto u32=[&](size_t p){return unsigned(wav[p])|(unsigned(wav[p+1])<<8)|(unsigned(wav[p+2])<<16)|(unsigned(wav[p+3])<<24);};
 bool pcm=false;size_t data=0,length=0;
 for(size_t p=12;p+8<=wav.size();){unsigned n=u32(p+4);if(n>wav.size()-p-8)return false;
  if(!std::memcmp(wav.data()+p,"fmt ",4)){if(n<16)return false;pcm=u16(p+8)==1&&u16(p+22)==16;}
  if(!std::memcmp(wav.data()+p,"data",4)){data=p+8;length=n;}
  p+=8+static_cast<size_t>(n)+(n&1);
 }
 if(!pcm||!data||length%2)return false;
 float gain=std::isfinite(percent)?std::clamp(percent,0.f,100.f)*.01f:0.f;
 for(size_t p=data;p<data+length;p+=2){short value{};std::memcpy(&value,wav.data()+p,2);value=static_cast<short>(std::lround(value*gain));std::memcpy(wav.data()+p,&value,2);}
 return true;
}
inline bool preview(){
 using Play=BOOL(WINAPI*)(LPCWSTR,HMODULE,DWORD);
 static HMODULE library=LoadLibraryW(L"winmm.dll");
 static Play play=library?reinterpret_cast<Play>(GetProcAddress(library,"PlaySoundW")):nullptr;
 static std::vector<unsigned char> playing;
 if(!play||sound<0||sound>=sound_count)return false;
 auto path=weaver::assets::find(std::wstring(L"sounds/hits/")+sounds[sound]);if(path.empty())return false;
 std::ifstream file(std::filesystem::path(path),std::ios::binary);if(!file)return false;
 file.seekg(0,std::ios::end);auto size=file.tellg();if(size<12||size>8*1024*1024)return false;file.seekg(0);
 std::vector<unsigned char> wav(static_cast<size_t>(size));if(!file.read(reinterpret_cast<char*>(wav.data()),size)||!adjust_volume(wav,volume))return false;
 if(!play(nullptr,nullptr,0))return false;
 playing=std::move(wav);
 return play(reinterpret_cast<LPCWSTR>(playing.data()),nullptr,0x0004|0x0001|0x0002)!=FALSE;
}
}
