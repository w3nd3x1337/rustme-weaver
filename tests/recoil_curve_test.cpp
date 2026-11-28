#include "../src/client/modules/combat/recoil_curve.hpp"
#include <iostream>
#include <limits>
int main(){
 using namespace client_gui::recoil_curve;
 auto pistol=restore({.06f,3.7125f,3.7125f},{.06f,0,0});
 auto yaw=restore({.14f,-.66f,.66f},{.14f,0,.8f});
 auto partial=restore({.1f,-4,-2},{.1f,0,-2});
 if(!pistol||pistol->minimum!=3.7125f||pistol->maximum!=3.7125f)return 1;
 if(!yaw||yaw->minimum!=-.66f||yaw->maximum!=.8f)return 2;
 if(!partial||partial->minimum!=-4||partial->maximum!=-2)return 3;
 if(restore({.06f,1,2},{.14f,0,0})||valid({0,2,1})||valid({-1,0,0})||valid({0,std::numeric_limits<float>::quiet_NaN(),0}))return 4;
 std::cout<<"PASS: pistol pitch/yaw restoration, external updates, partial writes and stale-frame guards\n";
}
