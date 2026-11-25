#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include "client/modules/visuals/skin_bundle_catalog.hpp"
namespace client_gui::skin_bundle {
struct Bytes {const unsigned char* data{};std::size_t size{};explicit operator bool()const{return data&&size;}};
inline Bytes resource_from(HMODULE module,unsigned id){
 if(!module||!id||id>65535)return {};
 auto info=FindResourceW(module,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));if(!info)return {};
 DWORD size=SizeofResource(module,info);if(!size)return {};
 auto handle=LoadResource(module,info);if(!handle)return {};
 return {static_cast<const unsigned char*>(LockResource(handle)),size};
}
inline Bytes resource(unsigned id){
 HMODULE module{};
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&resource),&module))return {};
 return resource_from(module,id);
}
inline const Record* find(std::string_view weapon,std::string_view variant){for(const auto& item:catalog)if(weapon==item.weapon&&variant==item.variant)return &item;return nullptr;}
inline std::uint32_t u32(const unsigned char* data){std::uint32_t value{};std::memcpy(&value,data,sizeof(value));return value;}
inline bool valid_glb(Bytes bytes){
 if(!bytes||bytes.size<28||bytes.size>64*1024*1024||u32(bytes.data)!=0x46546c67||u32(bytes.data+4)!=2||u32(bytes.data+8)!=bytes.size)return false;
 bool json=false,bin=false;unsigned chunks=0;
 for(std::size_t offset=12;offset<bytes.size;){
  if(bytes.size-offset<8||++chunks>64)return false;
  auto length=u32(bytes.data+offset),type=u32(bytes.data+offset+4);offset+=8;
  if(length%4||length>bytes.size-offset)return false;
  if(chunks==1){if(type!=0x4e4f534a||!length)return false;json=true;}
  else if(type==0x004e4942){if(bin)return false;bin=true;}
  offset+=length;
 }
 return json&&bin;
}
inline bool valid_png(Bytes bytes){constexpr unsigned char signature[]{137,80,78,71,13,10,26,10};return bytes&&bytes.size>=33&&std::memcmp(bytes.data,signature,8)==0;}
inline Bytes model(const Record& item){auto bytes=resource(item.model);return valid_glb(bytes)?bytes:Bytes{};}
inline Bytes icon(const Record& item){auto bytes=resource(item.icon);return valid_png(bytes)?bytes:Bytes{};}
}
