#include "../tools/autodumper/probe_policy.hpp"
#include <iostream>
int main(){
 using read_probe::usable;
 bool ok=usable(true,true,true,0,0)&&usable(true,true,true,7,1)
  &&!usable(true,true,true,0,1)&&!usable(true,true,true,1,4)
  &&!usable(false,true,true,7,0)&&!usable(true,false,true,7,0)
  &&!usable(true,true,false,7,0);
 if(!ok)return 1;
 std::cout<<"PASS: transient remote failures accepted; unreadable core and broken lists rejected\n";
}
