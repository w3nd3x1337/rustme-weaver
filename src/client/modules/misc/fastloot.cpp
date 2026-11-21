#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/misc/fastloot.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <unordered_set>
namespace client_gui::fastloot {
bool enabled=false,hold_shift=true,all_slots=true;
int activation=0;
float rate=25;
std::atomic<unsigned> sent{0},available{0},confirmed{0},failed{0};
namespace {
ULONGLONG next_click{};
enum class Phase {Idle,Hover,Pressed,Await};
Phase phase=Phase::Idle;
Target pending{};unsigned attempts{};
uintptr_t current_screen{};
std::unordered_set<uintptr_t> visited;
POINT origin{},last_cursor{};
bool captured=false,shift_owned=false,left_owned=false;
bool key(bool down) {
    INPUT input{};input.type=INPUT_KEYBOARD;input.ki.wScan=static_cast<WORD>(MapVirtualKeyW(VK_LSHIFT,MAPVK_VK_TO_VSC));
    input.ki.dwFlags=KEYEVENTF_SCANCODE|(down?0:KEYEVENTF_KEYUP);
    if(SendInput(1,&input,sizeof(input))!=1)return false;
    shift_owned=down;return true;
}
bool mouse(bool down) {
    INPUT input{};input.type=INPUT_MOUSE;input.mi.dwFlags=down?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP;
    if(SendInput(1,&input,sizeof(input))!=1)return false;
    left_owned=down;return true;
}
}
void release() {
    if(left_owned){INPUT up{};up.type=INPUT_MOUSE;up.mi.dwFlags=MOUSEEVENTF_LEFTUP;if(SendInput(1,&up,sizeof(up))==1)left_owned=false;}
    if(shift_owned)key(false);
    if(captured){POINT now{};if(GetCursorPos(&now)&&now.x==last_cursor.x&&now.y==last_cursor.y&&GetForegroundWindow()==detail::game_window)SetCursorPos(origin.x,origin.y);}
    captured=false;current_screen=0;visited.clear();next_click=0;phase=Phase::Idle;pending={};attempts=0;
}
void tick(bool focused,bool menu_open,bool text_input,const Context& context) {
    available.store(static_cast<unsigned>(context.targets.size()));
    if(!enabled||!focused||menu_open||text_input||!context.screen||!(GetAsyncKeyState(activation==1?VK_RBUTTON:VK_MENU)&0x8000)){release();return;}
    if(current_screen!=context.screen){release();current_screen=context.screen;}
    bool use_shift=all_slots||hold_shift;
    if(!use_shift&&shift_owned&&!key(false))return;
    ULONGLONG now=GetTickCount64();if(next_click&&now<next_click)return;
    auto present=std::find_if(context.targets.begin(),context.targets.end(),[](const Target& value){return value.slot==pending.slot&&value.stack==pending.stack;});
    if(phase==Phase::Pressed) {
        if(!mouse(false))return;
        sent.fetch_add(1,std::memory_order_relaxed);phase=Phase::Await;next_click=now+180;return;
    }
    if(phase==Phase::Await) {
        if(present==context.targets.end()){confirmed.fetch_add(1,std::memory_order_relaxed);visited.insert(pending.slot);phase=Phase::Idle;}
        else if(attempts>=2){failed.fetch_add(1,std::memory_order_relaxed);visited.insert(pending.slot);phase=Phase::Idle;}
        else {phase=Phase::Hover;next_click=now+50;return;}
    }
    if(phase==Phase::Hover) {
        if(present==context.targets.end()){phase=Phase::Idle;return;}
        if(use_shift&&!(GetAsyncKeyState(VK_SHIFT)&0x8000)){if(!key(true))return;next_click=now+60;return;}
        if(!mouse(true))return;
        ++attempts;phase=Phase::Pressed;next_click=now+60;return;
    }
    if(GetAsyncKeyState(VK_LBUTTON)&0x8000)return;
    float speed=std::isfinite(rate)?std::clamp(rate,2.f,40.f):25.f;
    POINT cursor{};if(!GetCursorPos(&cursor))return;
    POINT client_cursor=cursor;if(!ScreenToClient(detail::game_window,&client_cursor))return;
    const Target* target=nullptr;
    for(const auto& slot:context.targets){
        if(visited.count(slot.slot))continue;
        if(!all_slots&&(std::abs(client_cursor.x-slot.x)>28||std::abs(client_cursor.y-slot.y)>28))continue;
        target=&slot;break;
    }
    if(!target){if(shift_owned)key(false);return;}
    if(use_shift&&!shift_owned&&!(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!key(true))return;
    if(all_slots){
        POINT point{target->x,target->y};if(!ClientToScreen(detail::game_window,&point)){release();return;}
        if(!captured){origin=cursor;captured=true;}
        if(!SetCursorPos(point.x,point.y)){release();return;}last_cursor=point;
    }
    pending=*target;attempts=0;phase=Phase::Hover;
    next_click=now+std::max<ULONGLONG>(60,static_cast<ULONGLONG>(1000.f/speed));
}
}
