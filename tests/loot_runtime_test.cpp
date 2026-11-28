#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "minhook/include/MinHook.h"
namespace client_gui::detail {HWND game_window{};std::atomic<bool> menu_open{false};}
namespace internal_client {
std::atomic<bool> stop_requested{false};
struct CallbackGuard {};
client_gui::fastloot::Context fixture;
client_gui::fastloot::Context loot_context(){return fixture;}
void log_line(const std::string&){}
#include "client/hooks/loot_bridge.inc"
}
namespace {
namespace fl=client_gui::fastloot;
namespace bridge=internal_client::loot_bridge;
void require(bool good,const char* message){if(!good)throw std::runtime_error(message);}
struct Sent {uintptr_t slot;bool armor,shift;};
std::vector<Sent> requests;
bool accept=true;
bool send(const fl::Context&,const fl::Target& target,bool armor,bool shift){if(!accept)return false;requests.push_back({target.slot,armor,shift});return true;}
int window_token;
int buttons_down{},buttons_up{},keys_down{},keys_up{},physical_key{};
double callback_x{},callback_y{};
bridge::Window* window(){return &window_token;}
HWND hwnd(bridge::Window*){return client_gui::detail::game_window;}
void cursor(bridge::Window*,double x,double y){callback_x=x;callback_y=y;}
void button(bridge::Window*,int,int action,int){action?++buttons_down:++buttons_up;}
void key(bridge::Window*,int,int,int action,int){action?++keys_down:++keys_up;}
bridge::Cursor cursor_callback=&cursor;
bridge::Button button_callback=&button;
bridge::Key key_callback=&key;
bridge::Cursor set_cursor(bridge::Window*,bridge::Cursor value){auto old=cursor_callback;cursor_callback=value;return old;}
bridge::Button set_button(bridge::Window*,bridge::Button value){auto old=button_callback;button_callback=value;return old;}
bridge::Key set_key(bridge::Window*,bridge::Key value){auto old=key_callback;key_callback=value;return old;}
int get_key(bridge::Window*,int code){return physical_key==code?1:0;}
int get_button(bridge::Window*,int){return 0;}
int scan(int code){return code;}
void get_cursor(bridge::Window*,double* x,double* y){if(x)*x=10;if(y)*y=20;}
void size(bridge::Window*,int* w,int* h){*w=640;*h=480;}
void controller(){
 fl::set_action_sender(&send);fl::enabled=true;fl::activation=2;fl::instant=true;fl::all_slots=true;client_gui::autoarmor::enabled=true;
 fl::Input input{true,false,false,false,false,0,0,100};
 fl::Context context{1,{{100,10,10,1000,"rock"},{101,20,20,1001,"rifle_bullet"}},true};
 for(unsigned n=0;n<7;++n)context.targets.push_back({200+n,30,30,2000+n,n==6?"future_armor":"road_signs_gloves",true});
 for(unsigned n=0;n<9;++n){
  fl::tick(input,context);require(requests.size()==n+1,"slot was skipped");
  auto request=requests.back();require(request.armor==(n<7),"armor must precede other loot");require(request.shift==(n>=7),"equip uses Ctrl; ordinary loot uses Shift");
  context.targets.erase(std::remove_if(context.targets.begin(),context.targets.end(),[&](const auto& t){return t.slot==request.slot;}),context.targets.end());++input.now;
 }
 fl::tick(input,context);require(requests.size()==9&&fl::confirmed.load()==9,"last slot confirmation missing");
 fl::release();requests.clear();context.targets={{7,10,10,70,"shirt"}};
 input.now=1000;fl::tick(input,context);require(requests.size()==1,"single armor not sent");
 input.now=1499;fl::tick(input,context);require(requests.size()==1,"must wait for confirmation");
 input.now=1500;fl::tick(input,context);require(requests.size()==1,"failed action needs backoff");
 input.now=1580;fl::tick(input,context);require(requests.size()==2,"last slot must retry");
 input.now=2080;fl::tick(input,context);input.now=2160;fl::tick(input,context);require(requests.size()==3,"second retry missing");
 input.now=2660;fl::tick(input,context);input.now=3660;fl::tick(input,context);require(requests.size()==4,"failed slots must not be blacklisted forever");
 fl::release();requests.clear();input.menu_open=true;fl::tick(input,context);require(requests.empty(),"menu cancellation failed");
 input.menu_open=false;input.focused=false;fl::tick(input,context);require(requests.empty(),"focus cancellation failed");input.focused=true;
 client_gui::autoarmor::enabled=false;fl::activation=0;fl::tick(input,context);require(requests.empty(),"hold activation ignored");
 input.activation_down=true;accept=false;fl::tick(input,context);require(requests.empty(),"rejected backend action counted");accept=true;fl::tick(input,context);require(requests.size()==1,"backend recovery failed");
 fl::release();fl::set_action_sender(nullptr);
}
void callbacks(){
 auto& fixture=internal_client::fixture;
 auto window_handle=CreateWindowExW(0,L"STATIC",L"Loot callback test",WS_OVERLAPPEDWINDOW,0,0,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 require(window_handle!=nullptr,"test window creation failed");client_gui::detail::game_window=window_handle;
 bridge::current=&window;bridge::win32_window=&hwnd;bridge::set_cursor=&set_cursor;bridge::set_button=&set_button;bridge::set_key=&set_key;bridge::original_key=&get_key;bridge::original_button=&get_button;bridge::original_cursor=&get_cursor;bridge::scancode=&scan;bridge::window_size=&size;
 fixture={3,{{7,100,120,70,"metal_facemask"}},true};
 auto target=fixture.targets.front();POINT before{},after{};GetCursorPos(&before);
 require(!bridge::send(fixture,target,true,false),"must dispatch on event thread only");bridge::dispatching=true;
 auto stale=target;stale.stack=71;require(!bridge::send(fixture,stale,true,false),"stale source must be rejected");
 require(bridge::send(fixture,target,true,false),"callback action failed");require(buttons_down==1&&buttons_up==0&&keys_down==1,"press/modifier callbacks missing");
 require(bridge::key_state(window(),341)==1&&bridge::mouse_state(window(),0)==1,"virtual key/button state missing");
 require(!bridge::send(fixture,target,true,false),"overlapping dispatch accepted");
 bridge::finish(window());require(buttons_up==1&&keys_up==1&&!bridge::busy.load(),"release not delivered on next event cycle");
 require(bridge::key_state(window(),341)==0&&bridge::mouse_state(window(),0)==0&&callback_x==10&&callback_y==20,"virtual input state was not restored");
 physical_key=341;require(bridge::send(fixture,target,true,false),"user-held Ctrl should work");bridge::finish(window());require(keys_down==1&&keys_up==1,"must not release user's modifier");
 physical_key=340;require(!bridge::send(fixture,target,true,false),"conflicting user-held modifier accepted");physical_key=0;
 GetCursorPos(&after);require(before.x==after.x&&before.y==after.y,"system cursor moved");
 bridge::dispatching=false;DestroyWindow(window_handle);client_gui::detail::game_window=nullptr;
}
}
int main(){try{controller();callbacks();std::cout<<"PASS: all seven equipment slots, armor priority, confirmation, retries, cancellation, native callbacks and cursor preservation\n";return 0;}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
