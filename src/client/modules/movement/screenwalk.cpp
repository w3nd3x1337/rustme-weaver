#include "client/modules/movement/screenwalk.hpp"
#include "client/modules/movement/freecam.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "api/managers/binds/bindManager.hpp"
#include <atomic>
namespace client_gui::screen_walk {
namespace {Bridge bridge{};std::atomic<bool> pass_keys{false};std::array<std::atomic<int>,7> keys{{'W','A','S','D',VK_SPACE,VK_LCONTROL,VK_LSHIFT}};}
bool allowed(const Context& c){return c.enabled&&c.focused&&!c.text&&!c.capture&&(c.menu||(!c.only_gui&&c.container));}
int virtual_key(int key){if(key>=65&&key<=90||key>=48&&key<=57||key==32)return key;if(key>=290&&key<=313)return VK_F1+key-290;if(key>=320&&key<=329)return VK_NUMPAD0+key-320;switch(key){case 256:return VK_ESCAPE;case 257:case 335:return VK_RETURN;case 258:return VK_TAB;case 259:return VK_BACK;case 260:return VK_INSERT;case 261:return VK_DELETE;case 262:return VK_RIGHT;case 263:return VK_LEFT;case 264:return VK_DOWN;case 265:return VK_UP;case 266:return VK_PRIOR;case 267:return VK_NEXT;case 268:return VK_HOME;case 269:return VK_END;case 340:return VK_LSHIFT;case 344:return VK_RSHIFT;case 341:return VK_LCONTROL;case 345:return VK_RCONTROL;case 342:return VK_LMENU;case 346:return VK_RMENU;case 343:return VK_LWIN;case 347:return VK_RWIN;case 330:return VK_DECIMAL;case 331:return VK_DIVIDE;case 332:return VK_MULTIPLY;case 333:return VK_SUBTRACT;case 334:return VK_ADD;case 39:return VK_OEM_7;case 44:return VK_OEM_COMMA;case 45:return VK_OEM_MINUS;case 46:return VK_OEM_PERIOD;case 47:return VK_OEM_2;case 59:return VK_OEM_1;case 61:return VK_OEM_PLUS;case 91:return VK_OEM_4;case 92:return VK_OEM_5;case 93:return VK_OEM_6;case 96:return VK_OEM_3;default:return 0;}}
void set_bridge(Bridge value){bridge=value;}
void update(){using namespace detail;bool capturing=lunaris::binds::captureTarget()!=nullptr||lunaris::binds::captureSetting()!=nullptr;pass_keys.store(screen_walk_on&&menu_open.load()&&!capturing&&!ImGui::GetIO().WantTextInput);if(!bridge)return;bridge(menu_open.load(),ImGui::GetIO().WantTextInput,lunaris::binds::captureTarget()!=nullptr||lunaris::binds::captureSetting()!=nullptr,game_window&&GetForegroundWindow()==game_window);}
void release(){pass_keys.store(false);if(bridge)bridge(false,true,true,false);}
void set_keys(const std::array<int,7>& values){for(unsigned i=0;i<7;++i)keys[i].store(values[i]);}
std::array<int,7> current_keys(){std::array<int,7> result{};for(unsigned i=0;i<7;++i)result[i]=keys[i].load();return result;}
bool movement_key(int vk){for(auto& key:keys){int value=key.load();if(vk==value||vk==VK_SHIFT&&(value==VK_LSHIFT||value==VK_RSHIFT)||vk==VK_CONTROL&&(value==VK_LCONTROL||value==VK_RCONTROL)||vk==VK_MENU&&(value==VK_LMENU||value==VK_RMENU))return true;}return false;}
bool forward_keyboard(){return pass_keys.load()&&detail::menu_open.load()&&!freecam::active.load();}
}
