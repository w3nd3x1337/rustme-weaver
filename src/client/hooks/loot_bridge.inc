// Run inventory actions through GLFW's existing game callbacks on its event thread.
// No OS cursor movement, SendInput, JNI lookup or server-state writes.
namespace loot_bridge {
using Window=void;
using Button=void(*)(Window*,int,int,int);
using Cursor=void(*)(Window*,double,double);
using Key=void(*)(Window*,int,int,int,int);
void(*original_poll)(){};
Window*(*current)(){};
void(*original_cursor)(Window*,double*,double*){};
int(*original_key)(Window*,int){};
int(*original_button)(Window*,int){};
Button(*set_button)(Window*,Button){};
Cursor(*set_cursor)(Window*,Cursor){};
Key(*set_key)(Window*,Key){};
int(*scancode)(int){};
void(*window_size)(Window*,int*,int*){};
HWND(*win32_window)(Window*){};
struct Action {Window* window{};Button button{};Cursor cursor{};Key key{};int modifier{},mods{};double x{},y{};bool owned{};} action;
std::atomic<bool> closing{false},busy{false};
std::atomic<bool> text_input{false};
thread_local bool dispatching=false;
void cursor_position(Window* window,double* x,double* y){
 CallbackGuard guard;
 if(action.window==window&&busy.load()){if(x)*x=action.x;if(y)*y=action.y;return;}
 original_cursor(window,x,y);
}
int key_state(Window* window,int key){CallbackGuard guard;if(action.window==window&&busy.load()&&key==action.modifier)return 1;return original_key(window,key);}
int mouse_state(Window* window,int button){CallbackGuard guard;if(action.window==window&&busy.load()&&button==0)return 1;return original_button(window,button);}
void finish(Window* window){
 if(!busy.load())return;
 busy.store(false);
 if(window==action.window){
  action.button(window,0,0,action.mods);
  if(action.owned)action.key(window,action.modifier,scancode(action.modifier),0,0);
  double x{},y{};original_cursor(window,&x,&y);action.cursor(window,x,y);
 }
 action={};
}
bool send(const client_gui::fastloot::Context& context,const client_gui::fastloot::Target& target,bool armor,bool shift){
 if(!dispatching||closing.load()||busy.load()||!context.screen)return false;
 Window* window=current();if(!window||win32_window(window)!=client_gui::detail::game_window)return false;
 // Recheck the exact source stack immediately before dispatching the action.
 auto fresh=loot_context();if(fresh.screen!=context.screen)return false;
 auto found=std::find_if(fresh.targets.begin(),fresh.targets.end(),[&](const auto& t){return t.slot==target.slot&&t.stack==target.stack&&t.identifier==target.identifier;});
 if(found==fresh.targets.end())return false;
 auto button=set_button(window,nullptr);set_button(window,button);
 auto cursor=set_cursor(window,nullptr);set_cursor(window,cursor);
 auto key=set_key(window,nullptr);set_key(window,key);
 if(!button||!cursor||!key)return false;
 RECT client{};int width{},height{};if(!GetClientRect(client_gui::detail::game_window,&client))return false;window_size(window,&width,&height);
 if(width<=0||height<=0||client.right<=0||client.bottom<=0)return false;
 int modifier=armor?341:(shift?340:0),mods=armor?2:(shift?1:0);
 // A user-held conflicting modifier changes quick-equip into another operation.
 if((armor&&(original_key(window,340)||original_key(window,344)))||(!armor&&(original_key(window,341)||original_key(window,345))))return false;
 action={window,button,cursor,key,modifier,mods,double(found->x)*width/client.right,double(found->y)*height/client.bottom,modifier&&original_key(window,modifier)==0};
 busy.store(true);
 if(action.owned)key(window,modifier,scancode(modifier),1,mods);
 cursor(window,action.x,action.y);button(window,0,1,mods);
 return true;
}
void poll(){
 CallbackGuard guard;
 original_poll();
 auto window=current();finish(window);
 if(stop_requested.load()||closing.load())return;
 dispatching=true;
 try{client_gui::fastloot::tick(GetForegroundWindow()==client_gui::detail::game_window,client_gui::detail::menu_open.load(),text_input.load(),(client_gui::fastloot::enabled||client_gui::autoarmor::enabled)?loot_context():client_gui::fastloot::Context{});}catch(...){client_gui::fastloot::release();}
 dispatching=false;
}
void install(){
 HMODULE library=GetModuleHandleW(L"glfw.dll");if(!library)library=GetModuleHandleW(L"glfw3.dll");
 if(!library){
  HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,GetCurrentProcessId());
  if(snapshot!=INVALID_HANDLE_VALUE){MODULEENTRY32W entry{};entry.dwSize=sizeof(entry);if(Module32FirstW(snapshot,&entry))do{if(GetProcAddress(entry.hModule,"glfwPollEvents")&&GetProcAddress(entry.hModule,"glfwSetMouseButtonCallback")){library=entry.hModule;break;}}while(Module32NextW(snapshot,&entry));CloseHandle(snapshot);}
 }
 if(!library){log_line("Inventory GLFW callback bridge unavailable: library not found");return;}
 auto proc=[&](const char* name){return GetProcAddress(library,name);};
 current=reinterpret_cast<decltype(current)>(proc("glfwGetCurrentContext"));set_button=reinterpret_cast<decltype(set_button)>(proc("glfwSetMouseButtonCallback"));set_cursor=reinterpret_cast<decltype(set_cursor)>(proc("glfwSetCursorPosCallback"));set_key=reinterpret_cast<decltype(set_key)>(proc("glfwSetKeyCallback"));scancode=reinterpret_cast<decltype(scancode)>(proc("glfwGetKeyScancode"));window_size=reinterpret_cast<decltype(window_size)>(proc("glfwGetWindowSize"));win32_window=reinterpret_cast<decltype(win32_window)>(proc("glfwGetWin32Window"));
 if(!current||!set_button||!set_cursor||!set_key||!scancode||!window_size||!win32_window)return;
 std::array<void*,4> targets{reinterpret_cast<void*>(proc("glfwPollEvents")),reinterpret_cast<void*>(proc("glfwGetCursorPos")),reinterpret_cast<void*>(proc("glfwGetKey")),reinterpret_cast<void*>(proc("glfwGetMouseButton"))};
 std::array<void*,4> replacements{reinterpret_cast<void*>(&poll),reinterpret_cast<void*>(&cursor_position),reinterpret_cast<void*>(&key_state),reinterpret_cast<void*>(&mouse_state)};
 std::array<void**,4> originals{reinterpret_cast<void**>(&original_poll),reinterpret_cast<void**>(&original_cursor),reinterpret_cast<void**>(&original_key),reinterpret_cast<void**>(&original_button)};
 size_t installed=0;
 for(;installed<targets.size();++installed)if(!targets[installed]||MH_CreateHook(targets[installed],replacements[installed],originals[installed])!=MH_OK)break;
 if(installed!=targets.size()){for(size_t i=0;i<installed;++i)MH_RemoveHook(targets[i]);return;}
 closing.store(false);client_gui::fastloot::set_action_sender(&send);log_line("Inventory GLFW callback bridge connected; OS cursor automation disabled");
}
void stop(){
 closing.store(true);auto deadline=GetTickCount64()+500;while(busy.load()&&GetTickCount64()<deadline)Sleep(1);
 client_gui::fastloot::set_action_sender(nullptr);
}
}
