#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <stdexcept>
int wmain(){
 try{
  WSADATA state{};if(WSAStartup(MAKEWORD(2,2),&state))throw std::runtime_error("WSAStartup");
  auto receive=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP),transmit=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(receive==INVALID_SOCKET||transmit==INVALID_SOCKET)throw std::runtime_error("socket");
  sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);if(bind(receive,(sockaddr*)&address,sizeof(address)))throw std::runtime_error("bind");int size=sizeof(address);getsockname(receive,(sockaddr*)&address,&size);DWORD timeout=2000;setsockopt(receive,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout));
  wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);auto directory=std::filesystem::path(file).parent_path();auto module=LoadLibraryW((directory/L"PacketProbe.dll").c_str());if(!module)throw std::runtime_error("LoadLibrary");using Entry=DWORD(WINAPI*)(void*);auto start=(Entry)GetProcAddress(module,"Start"),stop=(Entry)GetProcAddress(module,"Stop");if(!start||!stop||start((void*)1)!=1)throw std::runtime_error("Start");Sleep(250);
  std::string first="packet-observer-passive";if(sendto(transmit,first.data(),(int)first.size(),0,(sockaddr*)&address,sizeof(address))!=(int)first.size())throw std::runtime_error("sendto");char bytes[128]{};int length=recvfrom(receive,bytes,sizeof(bytes),0,nullptr,nullptr);if(length!=(int)first.size()||std::string(bytes,length)!=first)throw std::runtime_error("sendto payload changed");
  char a[]="scatter-",b[]="gather";WSABUF buffers[]{{8,a},{6,b}};DWORD sent=0;if(WSASendTo(transmit,buffers,2,&sent,0,(sockaddr*)&address,sizeof(address),nullptr,nullptr)||sent!=14)throw std::runtime_error("WSASendTo");length=recvfrom(receive,bytes,sizeof(bytes),0,nullptr,nullptr);if(length!=14||std::string(bytes,length)!="scatter-gather")throw std::runtime_error("WSASendTo payload changed");
  stop(nullptr);Sleep(500);std::ifstream status_file(directory/L"packet-status.json");std::string status((std::istreambuf_iterator<char>(status_file)),{});if(status.find("\"records\":2")==std::string::npos||status.find("\"running\":false")==std::string::npos)throw std::runtime_error("Capture count or shutdown invalid");closesocket(receive);closesocket(transmit);WSACleanup();std::cout<<"PASS: UDP/scatter-gather payloads unchanged, capture and shutdown verified"<<std::endl;return 0;
 }catch(const std::exception& error){std::cerr<<error.what()<<std::endl;return 1;}
}
