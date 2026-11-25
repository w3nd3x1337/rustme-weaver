#include "client/client.hpp"
#include <iostream>
int wmain(int argc,wchar_t** argv){
 if(argc!=3){std::cerr<<"ReadProbe.exe session-folder PID\n";return 2;}
 try{auto frame=internal_client::read_only_sample(argv[1],std::stoul(argv[2]));std::cout<<"camera="<<frame->camera_valid<<" input="<<frame->input_valid<<" total="<<frame->total<<" decoded="<<frame->entities.size()<<" failed="<<frame->failed<<" status="<<frame->hud.status.valid<<" user="<<frame->hud.user<<"\n";
  for(const auto& entity:frame->entities)std::cout<<entity.name<<" "<<entity.min.x<<","<<entity.min.y<<","<<entity.min.z<<" item="<<entity.item<<"\n";
  return frame->camera_valid&&frame->input_valid&&frame->failed==0?0:3;
 }catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
}
