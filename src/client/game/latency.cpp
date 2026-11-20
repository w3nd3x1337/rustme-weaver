#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include "client/game/latency.hpp"
#include "client/client.hpp"
#include <set>
#include <mutex>
namespace internal_client::latency {
namespace {HANDLE stop_event{},thread{};std::mutex mutex;Sample sample;
std::uint32_t destination(){DWORD bytes=0;if(GetExtendedTcpTable(nullptr,&bytes,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=ERROR_INSUFFICIENT_BUFFER||bytes>16*1024*1024)return 0;std::vector<unsigned char> data(bytes);if(GetExtendedTcpTable(data.data(),&bytes,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=NO_ERROR)return 0;auto* table=(MIB_TCPTABLE_OWNER_PID*)data.data();if(bytes<sizeof(DWORD)||table->dwNumEntries>(bytes-sizeof(DWORD))/sizeof(MIB_TCPROW_OWNER_PID))return 0;std::vector<Endpoint> endpoints;for(DWORD i=0;i<table->dwNumEntries;++i){const auto& row=table->table[i];if(row.dwOwningPid==GetCurrentProcessId()&&row.dwState==MIB_TCP_STATE_ESTAB&&row.dwRemoteAddr&&(ntohl(row.dwRemoteAddr)>>24)!=127)endpoints.push_back({row.dwRemoteAddr,ntohs((unsigned short)row.dwRemotePort)});}return choose_endpoint(endpoints);}
DWORD WINAPI run(void*){HANDLE icmp=IcmpCreateFile();if(icmp==INVALID_HANDLE_VALUE)return 0;while(WaitForSingleObject(stop_event,0)!=WAIT_OBJECT_0){Sample fresh;auto frame=std::atomic_load(&latest_frame);if(frame&&frame->world){fresh.address=destination();if(fresh.address){char payload[]="weaver-latency";std::vector<unsigned char> reply(sizeof(ICMP_ECHO_REPLY)+sizeof(payload)+8);if(IcmpSendEcho(icmp,fresh.address,payload,sizeof(payload),nullptr,reply.data(),(DWORD)reply.size(),600)){auto* echo=(ICMP_ECHO_REPLY*)reply.data();fresh.valid=echo->Status==IP_SUCCESS&&echo->Address==fresh.address;fresh.milliseconds=echo->RoundTripTime;fresh.tick=GetTickCount64();}}}{std::lock_guard<std::mutex> lock(mutex);sample=fresh;}if(WaitForSingleObject(stop_event,2000)==WAIT_OBJECT_0)break;}IcmpCloseHandle(icmp);return 0;}
}
std::uint32_t choose_endpoint(const std::vector<Endpoint>& endpoints){std::set<std::uint32_t> game,other;for(auto& e:endpoints){if(!e.address)continue;if(e.port==25565)game.insert(e.address);if(e.port!=80&&e.port!=443&&e.port!=8443)other.insert(e.address);}if(game.size()==1)return *game.begin();if(game.size()>1)return 0;return other.size()==1?*other.begin():0;}
void start(){if(thread)return;stop_event=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!stop_event)return;thread=CreateThread(nullptr,0,run,nullptr,0,nullptr);if(!thread){CloseHandle(stop_event);stop_event=nullptr;}}
void stop(){if(!thread)return;SetEvent(stop_event);WaitForSingleObject(thread,INFINITE);CloseHandle(thread);CloseHandle(stop_event);thread=stop_event=nullptr;std::lock_guard<std::mutex> lock(mutex);sample={};}
Sample current(){std::lock_guard<std::mutex> lock(mutex);auto value=sample;if(value.valid&&GetTickCount64()-value.tick>5000)value.valid=false;return value;}
}
