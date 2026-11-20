#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include "minhook/include/MinHook.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <string>

namespace {
using WsaSendTo=int(WSAAPI*)(SOCKET,LPWSABUF,DWORD,LPDWORD,DWORD,const sockaddr*,int,LPWSAOVERLAPPED,LPWSAOVERLAPPED_COMPLETION_ROUTINE);
using WsaSend=int(WSAAPI*)(SOCKET,LPWSABUF,DWORD,LPDWORD,DWORD,LPWSAOVERLAPPED,LPWSAOVERLAPPED_COMPLETION_ROUTINE);
using SendTo=int(WSAAPI*)(SOCKET,const char*,int,int,const sockaddr*,int);
using Send=int(WSAAPI*)(SOCKET,const char*,int,int);
WsaSendTo original_wsa_send_to{};WsaSend original_wsa_send{};SendTo original_send_to{};Send original_send{};
HMODULE module{};
std::atomic<bool> active{false},stop{false},capture_enabled{false};
std::atomic<unsigned> callbacks{0},dropped{0};
uintptr_t minecraft{};unsigned oop_shift{};bool test_mode{};
struct Record {uint64_t tick{},socket{};uint32_t api{},length{},captured{};std::array<float,6> angles;std::array<unsigned char,2048> data;};
std::array<Record,512> ring;
size_t ring_read{},ring_write{};
std::mutex ring_mutex;
struct Guard {Guard(){callbacks.fetch_add(1,std::memory_order_relaxed);}~Guard(){callbacks.fetch_sub(1,std::memory_order_relaxed);}};
bool copy(void* to,const void* from,size_t count) noexcept {__try{memcpy(to,from,count);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
template<class T>bool read(uintptr_t address,T& value){return address>=0x10000&&copy(&value,(const void*)address,sizeof(value));}
uintptr_t oop(uintptr_t address){uint32_t raw{};return read(address,raw)?(uintptr_t)raw<<oop_shift:0;}
void angles(std::array<float,6>& values){
 values.fill(std::numeric_limits<float>::quiet_NaN());if(!minecraft)return;
 uintptr_t handle{},mirror{};if(!read(minecraft+0x70,handle)||!read(handle,mirror))return;
 auto mc=oop(mirror+120),local=mc?oop(mc+124):0;if(!local)return;
 constexpr unsigned offsets[]{420,440,768,776,780,796};
 for(unsigned i=0;i<6;++i){float value{};if(read(local+offsets[i],value)&&std::isfinite(value)&&std::abs(value)<100000)values[i]=value;}
}
void capture(uint32_t api,SOCKET socket,LPWSABUF buffers,DWORD count) noexcept {
 if(!capture_enabled.load(std::memory_order_relaxed)||!buffers||count==0||count>64)return;
 try {
  Record record{};record.tick=GetTickCount64();record.socket=(uint64_t)socket;record.api=api;angles(record.angles);
  for(DWORD i=0;i<count;++i){WSABUF buffer{};if(!copy(&buffer,buffers+i,sizeof(buffer)))return;record.length+=buffer.len;auto available=record.data.size()-record.captured;auto size=static_cast<size_t>(std::min<ULONG>(buffer.len,static_cast<ULONG>(available)));if(size&&!copy(record.data.data()+record.captured,buffer.buf,size))return;record.captured+=static_cast<uint32_t>(size);}
  std::unique_lock<std::mutex> lock(ring_mutex,std::try_to_lock);if(!lock.owns_lock()){dropped.fetch_add(1);return;}auto next=(ring_write+1)%ring.size();if(next==ring_read){dropped.fetch_add(1);return;}ring[ring_write]=record;ring_write=next;
 }catch(...){dropped.fetch_add(1);}
}
int WSAAPI wsa_send_to(SOCKET socket,LPWSABUF buffers,DWORD count,LPDWORD sent,DWORD flags,const sockaddr* destination,int destination_size,LPWSAOVERLAPPED overlapped,LPWSAOVERLAPPED_COMPLETION_ROUTINE completion){Guard guard;capture(1,socket,buffers,count);return original_wsa_send_to(socket,buffers,count,sent,flags,destination,destination_size,overlapped,completion);}
int WSAAPI wsa_send(SOCKET socket,LPWSABUF buffers,DWORD count,LPDWORD sent,DWORD flags,LPWSAOVERLAPPED overlapped,LPWSAOVERLAPPED_COMPLETION_ROUTINE completion){Guard guard;capture(2,socket,buffers,count);return original_wsa_send(socket,buffers,count,sent,flags,overlapped,completion);}
int WSAAPI send_to(SOCKET socket,const char* data,int size,int flags,const sockaddr* destination,int destination_size){Guard guard;if(size>0){WSABUF buffer{static_cast<ULONG>(size),const_cast<char*>(data)};capture(3,socket,&buffer,1);}return original_send_to(socket,data,size,flags,destination,destination_size);}
int WSAAPI send_data(SOCKET socket,const char* data,int size,int flags){Guard guard;if(size>0){WSABUF buffer{static_cast<ULONG>(size),const_cast<char*>(data)};capture(4,socket,&buffer,1);}return original_send(socket,data,size,flags);}
uint64_t property(const std::string& text,const char* key){auto at=text.find(std::string("\"")+key+'"');if(at==std::string::npos)return 0;at=text.find(':',at);at=text.find_first_not_of(" \t\r\n\"",at+1);try{return std::stoull(text.substr(at),nullptr,0);}catch(...){return 0;}}
void check(MH_STATUS result){if(result!=MH_OK)throw std::runtime_error(MH_StatusToString(result));}
template<class T>void write(std::ofstream& file,const T& value){file.write((const char*)&value,sizeof(value));}
DWORD WINAPI worker(void*){
 wchar_t path[32768]{};GetModuleFileNameW(module,path,32768);auto directory=std::filesystem::path(path).parent_path(),output=directory;
 try {
  if(!test_mode){std::ifstream destination(directory/L"capture-path.txt",std::ios::binary);std::string target((std::istreambuf_iterator<char>(destination)),{});while(!target.empty()&&(target.back()=='\n'||target.back()=='\r'))target.pop_back();if(target.empty())throw std::runtime_error("Capture directory missing");output=std::filesystem::u8path(target);}
  std::filesystem::create_directories(output);
  std::ifstream session_file(directory/L"session.json");std::string session((std::istreambuf_iterator<char>(session_file)),{});if(property(session,"processId")==GetCurrentProcessId()){minecraft=(uintptr_t)property(session,"minecraftKlass");oop_shift=(unsigned)property(session,"oopShift");if(oop_shift>3)minecraft=0;}
  std::ofstream data(output/L"outgoing-packets.bin",std::ios::binary|std::ios::trunc);data.write("WPKT0001",8);uint32_t pid=GetCurrentProcessId();write(data,pid);
  check(MH_Initialize());
  check(MH_CreateHookApi(L"ws2_32.dll","WSASendTo",(void*)&wsa_send_to,(void**)&original_wsa_send_to));
  check(MH_CreateHookApi(L"ws2_32.dll","WSASend",(void*)&wsa_send,(void**)&original_wsa_send));
  check(MH_CreateHookApi(L"ws2_32.dll","sendto",(void*)&send_to,(void**)&original_send_to));
  check(MH_CreateHookApi(L"ws2_32.dll","send",(void*)&send_data,(void**)&original_send));
  check(MH_EnableHook(MH_ALL_HOOKS));capture_enabled.store(true);
  uint64_t started=GetTickCount64(),last_status=0;unsigned records=0;
  for(;;){
   for(;;){Record record{};{std::lock_guard<std::mutex> lock(ring_mutex);if(ring_read==ring_write)break;record=ring[ring_read];ring_read=(ring_read+1)%ring.size();}write(data,record.tick);write(data,record.socket);write(data,record.api);write(data,record.length);write(data,record.captured);data.write((const char*)record.angles.data(),sizeof(record.angles));data.write((const char*)record.data.data(),record.captured);records++;}
   if(stop.load()||GetTickCount64()-started>=(test_mode?3000:90000)||records>=5000)break;
   if(GetTickCount64()-last_status>=250){std::ofstream status(output/L"packet-status.json");status<<"{\"pid\":"<<GetCurrentProcessId()<<",\"running\":true,\"records\":"<<records<<",\"dropped\":"<<dropped.load()<<",\"anglesAvailable\":"<<(minecraft?"true":"false")<<'}';data.flush();last_status=GetTickCount64();}
   Sleep(5);
  }
  capture_enabled.store(false);MH_DisableHook(MH_ALL_HOOKS);auto deadline=GetTickCount64()+5000;while(callbacks.load()&&GetTickCount64()<deadline)Sleep(5);if(!callbacks.load()){MH_RemoveHook(MH_ALL_HOOKS);MH_Uninitialize();}
  data.flush();std::ofstream status(output/L"packet-status.json");status<<"{\"pid\":"<<GetCurrentProcessId()<<",\"running\":false,\"records\":"<<records<<",\"dropped\":"<<dropped.load()<<'}';
 }catch(const std::exception& error){capture_enabled.store(false);MH_DisableHook(MH_ALL_HOOKS);std::ofstream log(output/L"packet-error.txt");log<<error.what();}
 active.store(false);return 0;
}
}
extern "C" __declspec(dllexport) DWORD WINAPI Start(void* argument){if(active.exchange(true))return 2;test_mode=argument==(void*)1;stop.store(false);ring_read=ring_write=0;dropped.store(0);auto thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(!thread){active.store(false);return 0;}CloseHandle(thread);return 1;}
extern "C" __declspec(dllexport) DWORD WINAPI Stop(void*){capture_enabled.store(false);stop.store(true);return 1;}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,void*){if(reason==DLL_PROCESS_ATTACH){module=instance;DisableThreadLibraryCalls(instance);}return TRUE;}
