#include "client/modules/visuals/perspective.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cfloat>
#include "api/managers/binds/bindManager.hpp"
#include "client/modules/visuals/zoom.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/movement/freecam.hpp"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace client_gui::detail {
std::string bind_name(int key) {
    if (key == -1) return "Wheel Up";
    if (key == -2) return "Wheel Down";
    if (key == 0) return "None";
    if (key == VK_MBUTTON) return "Mouse 3";
    if (key == VK_LBUTTON) return "Mouse 1";
    if (key == VK_RBUTTON) return "Mouse 2";
    if (key == VK_XBUTTON1) return "Mouse 4";
    if (key == VK_XBUTTON2) return "Mouse 5";
    char text[64]{};
    LONG scan = static_cast<LONG>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16;
    if (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN || key == VK_DELETE || key == VK_HOME || key == VK_END || key == VK_PRIOR || key == VK_NEXT) scan |= 1 << 24;
    if (GetKeyNameTextA(scan, text, sizeof(text))) return text;
    return "Key " + std::to_string(key);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    WNDPROC previous = original_proc.load();
    if (!previous) return DefWindowProcW(window, message, wparam, lparam);
    if(wparam==VK_INSERT&&(message==WM_KEYDOWN||message==WM_SYSKEYDOWN||message==WM_KEYUP||message==WM_SYSKEYUP)){
        if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&!(lparam&(1LL<<30)))menu_open.store(!menu_open.load());
        return 0;
    }
    if(client_gui::perspective::ready.load()&&(message==WM_KEYDOWN||message==WM_SYSKEYDOWN||message==WM_KEYUP||message==WM_SYSKEYUP)&&wparam==VK_F5){
        if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&!(lparam&(1LL<<30))&&!menu_open.load()&&GetForegroundWindow()==window)client_gui::perspective::request();
        return 0;
    }
    if(client_gui::perspective::ready.load()&&message==WM_INPUT){RAWINPUT raw{};UINT bytes=sizeof(raw);if(GetRawInputData((HRAWINPUT)lparam,RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=(UINT)-1&&raw.header.dwType==RIM_TYPEKEYBOARD&&raw.data.keyboard.VKey==VK_F5)return DefWindowProcW(window,message,wparam,lparam);}
    if(message==WM_MOUSEWHEEL&&zoom::wheel((float)GET_WHEEL_DELTA_WPARAM(wparam)/WHEEL_DELTA))return 0;
    if (message == WM_KILLFOCUS) menu_open.store(false);
    if (message >= WM_KEYFIRST && message <= WM_KEYLAST || message >= WM_MOUSEFIRST && message <= WM_MOUSELAST || message == WM_KILLFOCUS || message == WM_SETFOCUS) {
        std::lock_guard<std::mutex> lock(event_mutex);
        if (events.size() < 4096) events.push_back({window, message, wparam, lparam});
    }
    if (message == WM_SETCURSOR && menu_open.load()) { SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512))); return TRUE; }
    if ((wparam == VK_RSHIFT || (wparam == VK_SHIFT && (lparam & (1LL << 24)))) && (message == WM_KEYDOWN || message == WM_KEYUP)) return 0;
    if (menu_open.load() && (message == WM_INPUT || message >= WM_KEYFIRST && message <= WM_KEYLAST || message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)) {
        const bool forward=screen_walk::forward_keyboard();
        if((message==WM_KEYUP||message==WM_SYSKEYUP)&&screen_walk::movement_key((int)wparam))return CallWindowProcW(previous,window,message,wparam,lparam);
        if(forward&&(message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&screen_walk::movement_key((int)wparam))return CallWindowProcW(previous,window,message,wparam,lparam);
        if(message==WM_INPUT){RAWINPUT raw{};UINT bytes=sizeof(raw);if(GetRawInputData((HRAWINPUT)lparam,RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=(UINT)-1&&raw.header.dwType==RIM_TYPEKEYBOARD&&screen_walk::movement_key(raw.data.keyboard.VKey)&&((raw.data.keyboard.Flags&RI_KEY_BREAK)||forward))return CallWindowProcW(previous,window,message,wparam,lparam);}
        if (message == WM_INPUT) return DefWindowProcW(window, message, wparam, lparam);
        return 0;
    }
    if(freecam::active.load()&&!menu_open.load()){
        if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&screen_walk::movement_key((int)wparam))return 0;
        if(message==WM_LBUTTONDOWN||message==WM_RBUTTONDOWN||message==WM_LBUTTONDBLCLK||message==WM_RBUTTONDBLCLK)return 0;
        if(message==WM_INPUT){RAWINPUT raw{};UINT bytes=sizeof(raw);if(GetRawInputData((HRAWINPUT)lparam,RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=(UINT)-1&&raw.header.dwType==RIM_TYPEKEYBOARD&&!(raw.data.keyboard.Flags&RI_KEY_BREAK)&&screen_walk::movement_key(raw.data.keyboard.VKey))return DefWindowProcW(window,message,wparam,lparam);}
    }
    if(client_gui::display::chat_open()&&!menu_open.load()&&(message==WM_LBUTTONDOWN||message==WM_LBUTTONUP)&&client_gui::display::captures_mouse((float)(short)LOWORD(lparam),(float)(short)HIWORD(lparam),message==WM_LBUTTONDOWN))return 0;
    return CallWindowProcW(previous, window, message, wparam, lparam);
}

void process_events() {
 std::vector<Event> pending;{std::lock_guard<std::mutex> lock(event_mutex);pending.swap(events);}
 for(const auto& event:pending) {
  ImGui_ImplWin32_WndProcHandler(event.window,event.message,event.wparam,event.lparam);
  int key=0;bool down=false,changed=false;
  if(event.message==WM_KEYDOWN||event.message==WM_SYSKEYDOWN||event.message==WM_KEYUP||event.message==WM_SYSKEYUP){key=static_cast<int>(event.wparam);down=event.message==WM_KEYDOWN||event.message==WM_SYSKEYDOWN;changed=true;}
  if(event.message==WM_LBUTTONDOWN||event.message==WM_LBUTTONUP){key=VK_LBUTTON;down=event.message==WM_LBUTTONDOWN;changed=true;}
  if(event.message==WM_RBUTTONDOWN||event.message==WM_RBUTTONUP){key=VK_RBUTTON;down=event.message==WM_RBUTTONDOWN;changed=true;}
  if(event.message==WM_MBUTTONDOWN||event.message==WM_MBUTTONUP){key=VK_MBUTTON;down=event.message==WM_MBUTTONDOWN;changed=true;if(down)weaver::binds::mouseBind(VK_MBUTTON,menu_open.load());}
  if(event.message==WM_XBUTTONDOWN||event.message==WM_XBUTTONUP){key=HIWORD(event.wparam)==XBUTTON1?VK_XBUTTON1:VK_XBUTTON2;down=event.message==WM_XBUTTONDOWN;changed=true;}
  if(changed)weaver::binds::keyEvent(key,down);
  if(event.message==WM_MOUSEWHEEL)weaver::binds::mouseBind(GET_WHEEL_DELTA_WPARAM(event.wparam)>0?-1:-2,menu_open.load());
  if(event.message==WM_KILLFOCUS){weaver::binds::clearKeys();weaver::binds::cancelCapture();}
 }
}

void update_cursor() {
    bool release = (menu_open.load() || client_gui::display::chat_open()) && GetForegroundWindow() == game_window;
    if (release) {
        if (!cursor_released) {
            saved_clip_valid = GetClipCursor(&saved_clip) != FALSE;
            CURSORINFO info{ sizeof(CURSORINFO) };
            for (unsigned i = 0; i < 16 && GetCursorInfo(&info) && !(info.flags & CURSOR_SHOWING); ++i) { ShowCursor(TRUE); ++cursor_increments; }
            cursor_released = true;
        }
        ClipCursor(nullptr); SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
    } else if (cursor_released) {
        while (cursor_increments > 0) { ShowCursor(FALSE); --cursor_increments; }
        if (saved_clip_valid && GetForegroundWindow() == game_window) ClipCursor(&saved_clip);
        cursor_released = false;
    }
}


}
namespace client_gui {
using namespace detail;
void detach_input() {
    WNDPROC previous = original_proc.load();
    if (previous && IsWindow(game_window) && reinterpret_cast<WNDPROC>(GetWindowLongPtrW(game_window,GWLP_WNDPROC)) == window_proc) SetWindowLongPtrW(game_window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previous));
    menu_open.store(false); update_cursor();
}

int esp_bind() { return binding.load(); }
}
