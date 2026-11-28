#include "client/client.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include <iostream>
#include "probe_policy.hpp"
int wmain(int argc,wchar_t** argv){
 if(argc!=3){std::cerr<<"ReadProbe.exe session-folder PID\n";return 2;}
 try{client_gui::world_esp::enabled=true;client_gui::native_skins::enabled=true;
  std::shared_ptr<const internal_client::Frame> frame;unsigned good=0;std::string last_error;
  for(unsigned attempt=0;attempt<4;++attempt){
   try{auto next=internal_client::read_only_sample(argv[1],std::stoul(argv[2]));
    bool usable=read_probe::usable(next->camera_valid,next->input_valid,next->hud.status.valid,next->entities.size(),next->failed);
    std::cout<<"sample="<<attempt+1<<" usable="<<usable<<" decoded="<<next->entities.size()<<" failed="<<next->failed<<"\n";
    frame=std::move(next);if(usable&&++good>=2)break;
   }catch(const std::exception& error){last_error=error.what();std::cout<<"sample="<<attempt+1<<" error="<<last_error<<"\n";}
   Sleep(75);
  }
  if(!frame)throw std::runtime_error(last_error.empty()?"no readable game snapshot":last_error);
  std::cout<<"camera="<<frame->camera_valid<<" input="<<frame->input_valid<<" total="<<frame->total<<" decoded="<<frame->entities.size()<<" failed="<<frame->failed<<" status="<<frame->hud.status.valid<<" user="<<frame->hud.user<<"\n";
  std::cout<<"local_item="<<frame->local_item<<" markers="<<frame->markers.size()<<" projectile="<<frame->ballistics.valid<<" health="<<frame->hud.status.health<<"\n";
  std::cout<<"skin_weapon="<<frame->skin_weapon<<" skin_materials="<<frame->skin_textures.size()<<"\n";
  for(const auto& entity:frame->entities)std::cout<<entity.name<<" "<<entity.min.x<<","<<entity.min.y<<","<<entity.min.z<<" item="<<entity.item<<"\n";
  return good>=2?0:3;
 }catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
}
