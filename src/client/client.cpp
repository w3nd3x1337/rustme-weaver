#include "client/modules/misc/fastloot.hpp"
#include "client/modules/movement/freecam.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/hooks/hooks.hpp"
#include "client/render/renderer.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/game/latency.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <gl/GL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <unordered_set>
#include <cstring>

namespace internal_client {
HMODULE module_handle{};
std::atomic<bool> running{false},stop_requested{false},drawing_enabled{true};
std::atomic<unsigned> rendered_last_frame{0},swap_count{0},translate_count{0};
std::atomic<int> preferred_axis{-1};
std::filesystem::path directory;
std::shared_ptr<const Frame> latest_frame;
Session session;
std::mutex log_mutex;
void log_line(const std::string& text) {
    std::lock_guard<std::mutex> lock(log_mutex);
    std::ofstream file(directory / L"internal-log.txt", std::ios::app);
    file << GetTickCount64() << ' ' << text << '\n';
}
void save_status(const std::string& error = {}) {
    auto frame = std::atomic_load(&latest_frame);
    std::ofstream file(directory / L"internal-status.json");
    file << "{\"client\":\"weaver\",\"cameraValid\":" << (frame&&frame->camera_valid?"true":"false") << ",\"processId\":" << GetCurrentProcessId() << ",\"tick\":" << GetTickCount64() << ",\"running\":" << (running.load()?"true":"false")
         << ",\"enabled\":" << (drawing_enabled.load()?"true":"false") << ",\"players\":" << (frame?frame->total:0) << ",\"decoded\":" << (frame?frame->entities.size():0)
         << ",\"failed\":" << (frame?frame->failed:0) << ",\"renderedLastFrame\":" << rendered_last_frame.load() << ",\"swapCalls\":" << swap_count.load()
         << ",\"translateCalls\":" << translate_count.load() << ",\"axis\":" << preferred_axis.load()
         << ",\"chatOpen\":"<<(frame&&frame->hud.chat_open?"true":"false")<<",\"inputSettingsValid\":"<<(frame&&frame->input_valid?"true":"false")<<",\"recoilProfilePatched\":"<<(client_gui::detail::recoil_ready.load()?"true":"false")<<",\"fullbrightLightmapReady\":"<<(client_gui::detail::fullbright_ready.load()?"true":"false")
         << ",\"freecamActive\":"<<(client_gui::freecam::active.load()?"true":"false")
         << ",\"movementBindingsValid\":"<<(movement_bindings_valid()?"true":"false")<<",\"movementOverrideActive\":"<<(movement_override_active()?"true":"false")<<",\"projectileProfileValid\":"<<(frame&&frame->ballistics.valid?"true":"false")<<",\"pingValid\":"<<(frame&&frame->ballistics.ping_valid?"true":"false")<<",\"projectileSpeedPerTick\":"<<(frame&&frame->ballistics.valid?frame->ballistics.speed_per_tick:0)<<",\"pingMs\":"<<(frame&&frame->ballistics.ping_valid?frame->ballistics.ping_ms:0)<<",\"pingMeasured\":"<<(frame&&frame->ballistics.ping_valid&&frame->ballistics.measured_ping?"true":"false")
         << ",\"metabolismValid\":"<<(frame&&frame->hud.status.valid?"true":"false")<<",\"handsPasses\":"<<client_gui::hands::passes()<<",\"hurtCancellations\":"<<hurt_cancel_count()
         << ",\"aimInputError\":"<<client_gui::aim::last_error()<< ",\"aimDepthReady\":"<<(aim_depth_ready()?"true":"false")<<",\"aimVisiblePoints\":"<<aim_visible_points()<<",\"aimGainX\":"<<client_gui::aim::current_gain()[0]<<",\"aimGainY\":"<<client_gui::aim::current_gain()[1]<<",\"guiReady\":" << (client_gui::ready()?"true":"false") << ",\"guiOpen\":" << (client_gui::is_open()?"true":"false") << ",\"espBind\":" << client_gui::esp_bind() << ",\"error\":\"";
    for (char c : error) { if (c == '"' || c == '\\') file << '\\'; if (static_cast<unsigned char>(c) >= 32) file << c; }
    file << "\"}";
}

DWORD WINAPI worker(void*) {
    try {
        load_session();client_gui::items::set_resolver(&resolve_item_icon);
        std::atomic_store(&latest_frame, std::shared_ptr<const Frame>{});
        latency::start();client_gui::screen_walk::set_bridge(&update_screen_walk);install_hooks();
        log_line("hooks enabled");
        ULONGLONG last_status = 0;
        while (!stop_requested.load()) {
            std::string error;
            try { std::atomic_store(&latest_frame, sample()); }
            catch (const std::exception& e) { std::atomic_store(&latest_frame, std::shared_ptr<const Frame>{}); error = e.what(); }
            if (GetTickCount64() - last_status >= 1000) { save_status(error); last_status = GetTickCount64(); }
            Sleep(20);
        }
    } catch (const std::exception& e) { log_line(std::string("error: ") + e.what()); save_status(e.what()); }
    latency::stop();drawing_enabled.store(false);
    stop_requested.store(true);
    ULONGLONG gui_deadline = GetTickCount64() + 2000;
    while (client_gui::ready() && GetTickCount64() < gui_deadline) Sleep(10);
    client_gui::detach_input();
    remove_hooks();client_gui::fastloot::release();client_gui::screen_walk::release();update_game_effects(true);
    running.store(false); save_status("stopped"); log_line("stopped; DLL remains loaded until game exit");
    return 0;
}
}
using namespace internal_client;
extern "C" __declspec(dllexport) DWORD WINAPI Start(void*) {
    bool expected = false;
    if (!running.compare_exchange_strong(expected, true)) return 2;
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(module_handle, path, static_cast<DWORD>(std::size(path)))) { running.store(false); return 0; }
    directory = std::filesystem::path(path).parent_path();
    stop_requested.store(false); drawing_enabled.store(true);
    HANDLE thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    if (!thread) { running.store(false); return 0; }
    CloseHandle(thread); return 1;
}
extern "C" __declspec(dllexport) DWORD WINAPI Stop(void*) { stop_requested.store(true); return 1; }
