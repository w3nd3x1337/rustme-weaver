#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <tcpestats.h>
#include "client/game/latency.hpp"
#include "client/client.hpp"
#include <set>
#include <mutex>
namespace internal_client::latency {
namespace {
HANDLE stop_event{},thread{};std::mutex mutex;Sample sample;
bool connection(MIB_TCPROW& selected){
 DWORD bytes=0;if(GetExtendedTcpTable(nullptr,&bytes,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=ERROR_INSUFFICIENT_BUFFER||bytes>16*1024*1024)return false;
 std::vector<unsigned char> data(bytes);if(GetExtendedTcpTable(data.data(),&bytes,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=NO_ERROR)return false;
 auto* table=reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(data.data());if(bytes<sizeof(DWORD)||table->dwNumEntries>(bytes-sizeof(DWORD))/sizeof(MIB_TCPROW_OWNER_PID))return false;
 std::vector<Endpoint> endpoints;
 for(DWORD i=0;i<table->dwNumEntries;++i){const auto& row=table->table[i];if(row.dwOwningPid==GetCurrentProcessId()&&row.dwState==MIB_TCP_STATE_ESTAB&&row.dwRemoteAddr&&(ntohl(row.dwRemoteAddr)>>24)!=127)endpoints.push_back({row.dwRemoteAddr,ntohs(static_cast<unsigned short>(row.dwRemotePort))});}
 auto address=choose_endpoint(endpoints);if(!address)return false;
 const MIB_TCPROW_OWNER_PID* best=nullptr;
 for(DWORD i=0;i<table->dwNumEntries;++i){const auto& row=table->table[i];auto port=ntohs(static_cast<unsigned short>(row.dwRemotePort));if(row.dwOwningPid!=GetCurrentProcessId()||row.dwState!=MIB_TCP_STATE_ESTAB||row.dwRemoteAddr!=address||port==80||port==443||port==8443)continue;if(!best||port==25565)best=&row;}
 if(!best)return false;
 selected.dwState=best->dwState;selected.dwLocalAddr=best->dwLocalAddr;selected.dwLocalPort=best->dwLocalPort;selected.dwRemoteAddr=best->dwRemoteAddr;selected.dwRemotePort=best->dwRemotePort;return true;
}
bool same(const MIB_TCPROW& a,const MIB_TCPROW& b){return a.dwLocalAddr==b.dwLocalAddr&&a.dwLocalPort==b.dwLocalPort&&a.dwRemoteAddr==b.dwRemoteAddr&&a.dwRemotePort==b.dwRemotePort;}
void restore(MIB_TCPROW& row,bool& owned){if(owned){TCP_ESTATS_PATH_RW_v0 rw{};rw.EnableCollection=FALSE;SetPerTcpConnectionEStats(&row,TcpConnectionEstatsPath,reinterpret_cast<PUCHAR>(&rw),0,sizeof(rw),0);owned=false;}}
bool tcp_sample(MIB_TCPROW& row,Sample& fresh,bool& owned){
 TCP_ESTATS_PATH_RW_v0 rw{};TCP_ESTATS_PATH_ROD_v0 path{};
 auto code=GetPerTcpConnectionEStats(&row,TcpConnectionEstatsPath,reinterpret_cast<PUCHAR>(&rw),0,sizeof(rw),nullptr,0,0,reinterpret_cast<PUCHAR>(&path),0,sizeof(path));
 if(code!=NO_ERROR)return false;
 if(!rw.EnableCollection){rw.EnableCollection=TRUE;if(SetPerTcpConnectionEStats(&row,TcpConnectionEstatsPath,reinterpret_cast<PUCHAR>(&rw),0,sizeof(rw),0)==NO_ERROR)owned=true;return false;}
 if(!path.CountRtt||path.SmoothedRtt>5000)return false;
 fresh.valid=true;fresh.tcp=true;fresh.milliseconds=path.SmoothedRtt;fresh.tick=GetTickCount64();return true;
}
DWORD WINAPI run(void*){
 HANDLE icmp=IcmpCreateFile();MIB_TCPROW previous{};bool owned=false;
 while(WaitForSingleObject(stop_event,0)!=WAIT_OBJECT_0){
  Sample fresh;MIB_TCPROW row{};auto frame=std::atomic_load(&latest_frame);
  if(frame&&frame->world&&connection(row)){
   if(!same(row,previous)){restore(previous,owned);previous=row;}
   fresh.address=row.dwRemoteAddr;
   if(!tcp_sample(row,fresh,owned)&&icmp!=INVALID_HANDLE_VALUE){
    char payload[]="weaver-latency";std::vector<unsigned char> reply(sizeof(ICMP_ECHO_REPLY)+sizeof(payload)+8);
    if(IcmpSendEcho(icmp,fresh.address,payload,sizeof(payload),nullptr,reply.data(),DWORD(reply.size()),600)){
     auto* echo=reinterpret_cast<ICMP_ECHO_REPLY*>(reply.data());fresh.valid=echo->Status==IP_SUCCESS&&echo->Address==fresh.address;fresh.milliseconds=echo->RoundTripTime;fresh.tick=GetTickCount64();
    }
   }
  }else restore(previous,owned);
  {std::lock_guard<std::mutex> lock(mutex);sample=fresh;}
  if(WaitForSingleObject(stop_event,1000)==WAIT_OBJECT_0)break;
 }
 restore(previous,owned);if(icmp!=INVALID_HANDLE_VALUE)IcmpCloseHandle(icmp);return 0;
}
}
std::uint32_t choose_endpoint(const std::vector<Endpoint>& endpoints){std::set<std::uint32_t> game,other;for(auto& e:endpoints){if(!e.address)continue;if(e.port==25565)game.insert(e.address);if(e.port!=80&&e.port!=443&&e.port!=8443)other.insert(e.address);}if(game.size()==1)return *game.begin();if(game.size()>1)return 0;return other.size()==1?*other.begin():0;}
void start(){if(thread)return;stop_event=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!stop_event)return;thread=CreateThread(nullptr,0,run,nullptr,0,nullptr);if(!thread){CloseHandle(stop_event);stop_event=nullptr;}}
void stop(){if(!thread)return;SetEvent(stop_event);WaitForSingleObject(thread,INFINITE);CloseHandle(thread);CloseHandle(stop_event);thread=stop_event=nullptr;std::lock_guard<std::mutex> lock(mutex);sample={};}
Sample current(){std::lock_guard<std::mutex> lock(mutex);auto value=sample;if(value.valid&&GetTickCount64()-value.tick>5000)value.valid=false;return value;}
}
