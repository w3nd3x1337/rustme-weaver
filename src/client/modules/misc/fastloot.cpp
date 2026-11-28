#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <unordered_map>
namespace client_gui::fastloot {
bool enabled=false,hold_shift=true,all_slots=true,instant=true;
int activation=2;
float rate=25;
std::atomic<unsigned> sent{0},available{0},confirmed{0},failed{0};
std::atomic<bool> direct_ready{false};
namespace {
ActionSender sender{};
uintptr_t screen{};
Target pending{};
bool waiting{},pending_armor{};
uint64_t deadline{},next_action{};
struct Retry {unsigned attempts{};uint64_t after{};};
std::unordered_map<uintptr_t,Retry> retries;
}
void set_action_sender(ActionSender value){sender=value;direct_ready.store(value!=nullptr);release();}
void release(){screen=0;pending={};waiting=false;deadline=next_action=0;retries.clear();}
void tick(const Input& input,const Context& context){
 available.store(static_cast<unsigned>(context.targets.size()));
 bool armor=autoarmor::enabled&&context.corpse;
 bool loot=enabled&&(activation==2||input.activation_down);
 if((!armor&&!loot)||!input.focused||input.menu_open||input.text_input||!context.screen||!sender){release();return;}
 if(screen!=context.screen){release();screen=context.screen;}
 if(waiting){
  auto found=std::find_if(context.targets.begin(),context.targets.end(),[](const Target& t){return t.slot==pending.slot&&t.stack==pending.stack&&t.identifier==pending.identifier;});
  if(found==context.targets.end()){
   confirmed.fetch_add(1);if(pending_armor)autoarmor::equipped.fetch_add(1);
   retries.erase(pending.slot);waiting=false;
  }else if(input.now<deadline)return;
  else {failed.fetch_add(1);auto& retry=retries[pending.slot];++retry.attempts;retry.after=input.now+(retry.attempts>=3?1000:80);waiting=false;}
 }
 if(input.left_down||input.now<next_action)return;
 const Target* selected=nullptr;bool selected_armor=false;
 for(const auto& target:context.targets){
  auto retry=retries.find(target.slot);if(retry!=retries.end()&&input.now<retry->second.after)continue;
  bool clothing=armor&&(target.equipment||autoarmor::wearable(target.identifier));
  if(!clothing&&!loot)continue;
  if(!clothing&&!all_slots&&(std::abs(input.cursor_x-target.x)>28||std::abs(input.cursor_y-target.y)>28))continue;
  if(!selected||(clothing&&!selected_armor)||(clothing&&selected_armor&&autoarmor::priority(target.identifier)>autoarmor::priority(selected->identifier))){selected=&target;selected_armor=clothing;}
 }
 if(!selected)return;
 if(!sender(context,*selected,selected_armor,!selected_armor&&(all_slots||hold_shift)))return;
 pending=*selected;pending_armor=selected_armor;waiting=true;deadline=input.now+500;sent.fetch_add(1);
 auto speed=std::isfinite(rate)?std::clamp(rate,2.f,40.f):25.f;
 next_action=(instant||selected_armor)?input.now:input.now+static_cast<uint64_t>(1000.f/speed);
}
void tick(bool focused,bool menu_open,bool text_input,const Context& context){
 POINT cursor{};GetCursorPos(&cursor);ScreenToClient(detail::game_window,&cursor);
 Input input{focused,menu_open,text_input,(GetAsyncKeyState(activation==1?VK_RBUTTON:VK_MENU)&0x8000)!=0,(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0,cursor.x,cursor.y,GetTickCount64()};
 tick(input,context);
}
}
