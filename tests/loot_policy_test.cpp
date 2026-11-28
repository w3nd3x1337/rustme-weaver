#include "client/modules/misc/autoarmor.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include <limits>
#include <iostream>
int main(){
 namespace armor=client_gui::autoarmor;namespace shoot=client_gui::fastshoot;
 for(auto item:{"metal_facemask","metal_chestplate","road_sign_kilt","boots","m92","armored_cockpit_vehicle_module","wooden_arrow"}){
  bool expected=std::string_view(item)=="metal_facemask"||std::string_view(item)=="metal_chestplate"||std::string_view(item)=="road_sign_kilt"||std::string_view(item)=="boots";
  if(armor::wearable(item)!=expected)return 1;
 }
 if(armor::priority("metal_chestplate")<=armor::priority("burlap_shirt")||armor::priority("m92")||!armor::wearable("road_signs_kilt")||armor::priority("road_signs_kilt")!=4)return 2;
 if(shoot::scaled_rate(600000000,2)!=1200000000||shoot::scaled_rate(60000000000,2)!=60000000000||shoot::scaled_rate(0,2)||shoot::scaled_rate(100,std::numeric_limits<float>::quiet_NaN()))return 3;
 std::cout<<"PASS: clothing whitelist, armor priority, rate bounds and invalid input\n";
}
