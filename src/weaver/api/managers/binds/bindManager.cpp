#include "api/managers/binds/bindManager.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "client/render/menu_keys.hpp"
#include "util/logger/loggerUtil.hpp"

#include <atomic>
#include <cstdio>

namespace weaver::binds {
namespace {

std::atomic<Module*> g_capture{ nullptr };
std::atomic<BindSetting*> g_settingCapture{ nullptr };

bool g_prev[256] = {};
bool g_known[256] = {}, g_down[256] = {};
bool downNow(int vk) {return g_known[vk]?g_down[vk]:(GetAsyncKeyState(vk)&0x8000)!=0;}

struct Edges {
    bool polled[256] = {};
    bool edge[256] = {};

    bool pressed(int vk) {
        if (!polled[vk]) {
            polled[vk] = true;
            const bool down = downNow(vk);
            edge[vk] = down && !g_prev[vk];
            g_prev[vk] = down;
        }
        return edge[vk];
    }

    bool down(int vk) {
        pressed(vk);
        return g_prev[vk];
    }
};

void primeAll() {
    for (int vk = 1; vk < 256; ++vk) g_prev[vk] = downNow(vk);
}

bool bindable(int vk) {
    switch (vk) {
        case VK_LBUTTON: case VK_RBUTTON: case VK_CANCEL:
        case VK_MBUTTON:
        case VK_SHIFT: case VK_CONTROL: case VK_MENU:
        case weaver_UNLOAD_KEY:
        case renderer::MENU_KEY:
            return false;
        default:
            return vk > 0 && vk < 0xFF;
    }
}

BOOL CALLBACK childOfOurs(HWND h, LPARAM out) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    *reinterpret_cast<bool*>(out) = true;
    return FALSE;
}

Module* runCapture(Module* target, bool menuOpen, Edges& e) {
    static Module* last = nullptr;
    if (target && !menuOpen && g_capture.compare_exchange_strong(target, nullptr))
        target = nullptr;
    if (target != last) {
        last = target;
        if (target) primeAll();
        return target;
    }
    if (!target) return nullptr;

    int hit = 0;
    for (int vk = 1; vk < 0xFF; ++vk)
        if (e.pressed(vk) && !hit && bindable(vk)) hit = vk;
    if (!hit) return target;

    const int key = (hit == VK_ESCAPE || hit == VK_DELETE) ? 0 : hit;
    if (!g_capture.compare_exchange_strong(target, nullptr)) return g_capture.load();
    target->setKey(key);
    last = nullptr;
    LOG_INFO("bind {}: {}", target->name(), keyName(key));
    return nullptr;
}

}

bool gameFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return true;
    bool found = false;
    EnumChildWindows(fg, childOfOurs, reinterpret_cast<LPARAM>(&found));
    return found;
}

void tick(bool menuOpen) {
    Edges e;
    BindSetting* setting = g_settingCapture.load();
    static BindSetting* previous = nullptr;
    if (!menuOpen && setting) { g_settingCapture.store(nullptr); setting = nullptr; }
    if (setting != previous) {
        previous = setting;
        if (setting) primeAll();
    } else if (setting) {
        int hit = 0;
        for (int vk = 1; vk < 0xFF; ++vk)
            if (e.pressed(vk) && !hit && bindable(vk)) hit = vk;
        if (hit && g_settingCapture.compare_exchange_strong(setting, nullptr)) {
            if (setting->ref) *setting->ref = (hit == VK_ESCAPE || hit == VK_DELETE) ? 0 : hit;
            previous = nullptr;
            setting = nullptr;
        }
    }
    const Module* capturing = runCapture(g_capture.load(), menuOpen, e);

    // Minecraft releases the cursor for chat, inventory and container screens.
    // Keep polling key edges below so typing cannot queue a toggle for closing UI.
    CURSORINFO cursor{sizeof(CURSORINFO)};
    const bool block = menuOpen || capturing != nullptr || setting != nullptr ||
                       !GetCursorInfo(&cursor) || (cursor.flags & CURSOR_SHOWING);
    bool focused = false, focusChecked = false;
    for (Module* m : modules::all()) {
        const int k = m->key();
        if (k <= 0 || k >= 0xFF) {
            m->updateBind(false, false, false);
            continue;
        }
        const bool pressed = e.pressed(k);
        if (!m->holdBind() && !pressed) continue;
        if (!focusChecked) {
            focusChecked = true;
            focused = gameFocused();
        }
        m->updateBind(e.down(k), pressed, !block && focused);
    }
}

void beginCapture(Module* m) { g_settingCapture.store(nullptr); g_capture.store(m); }
void beginCapture(BindSetting* setting) { g_capture.store(nullptr); g_settingCapture.store(setting); }
BindSetting* captureSetting() { return g_settingCapture.load(); }
void cancelCapture() { g_capture.store(nullptr); g_settingCapture.store(nullptr); }
Module* captureTarget() { return g_capture.load(); }

void keyEvent(int vk,bool down) {if(vk>0&&vk<256){g_known[vk]=true;g_down[vk]=down;}}
void clearKeys() {for(int vk=0;vk<256;++vk){g_known[vk]=false;g_down[vk]=false;g_prev[vk]=false;}}
void mouseBind(int key,bool menuOpen) {
 if(auto* setting=g_settingCapture.load()) {if(setting->ref)*setting->ref=key;cancelCapture();return;}
 if(key<0&&g_capture.load()){g_capture.load()->setKey(key);cancelCapture();return;}
 if(key<0&&!menuOpen&&gameFocused()) {
  CURSORINFO cursor{sizeof(CURSORINFO)};
  if(!GetCursorInfo(&cursor)||(cursor.flags&CURSOR_SHOWING))return;
  for(auto* module:modules::all())if(module->key()==key)module->toggle();
 }
}
std::string keyName(int vk) {
    switch (vk) {
        case 0: return "нет";
        case -1: return "Колесо ↑";
        case -2: return "Колесо ↓";
        case VK_MBUTTON: return "СКМ";
        case VK_XBUTTON1: return "Mouse4";
        case VK_XBUTTON2: return "Mouse5";
        default: break;
    }
    UINT sc = MapVirtualKeyA((UINT)vk, MAPVK_VK_TO_VSC);
    switch (vk) {
        case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN: case VK_PRIOR:
        case VK_NEXT: case VK_END: case VK_HOME: case VK_INSERT: case VK_DELETE:
        case VK_DIVIDE: case VK_NUMLOCK: case VK_RCONTROL: case VK_RMENU: case VK_RSHIFT:
        case VK_LWIN: case VK_RWIN: case VK_APPS:
            sc |= 0x100;
            break;
        default: break;
    }
    char buf[64] = {};
    if (sc && GetKeyNameTextA((LONG)(sc << 16), buf, sizeof(buf)) > 0) return buf;
    char hex[16];
    sprintf_s(hex, "VK 0x%02X", vk);
    return hex;
}

}
