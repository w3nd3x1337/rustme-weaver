#include "client/modules/movement/nofall.hpp"
#include "client/modules/visuals/perspective.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/game/silent_runtime.hpp"
#include "client/modules/visuals/chams.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/movement/assist.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/hooks/hooks.hpp"
#include "client/render/renderer.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/game/latency.hpp"
#include <gl/GL.h>
#include "client/modules/movement/timer.hpp"
#include "client/modules/misc/fastloot.hpp"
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
    const auto finite=[](float value){return std::isfinite(value)?value:0.f;};
    auto frame = std::atomic_load(&latest_frame);
    unsigned held_items=0;if(frame)for(const auto& entity:frame->entities)if(!entity.item.empty())++held_items;
    std::ofstream file(directory / L"internal-status.json");
    file << "{\"client\":\"weaver\",\"cameraValid\":" << (frame&&frame->camera_valid?"true":"false") << ",\"processId\":" << GetCurrentProcessId() << ",\"tick\":" << GetTickCount64() << ",\"running\":" << (running.load()?"true":"false")
         << ",\"enabled\":" << (drawing_enabled.load()?"true":"false") << ",\"players\":" << (frame?frame->total:0) << ",\"decoded\":" << (frame?frame->entities.size():0)
         << ",\"failed\":" << (frame?frame->failed:0) << ",\"renderedLastFrame\":" << rendered_last_frame.load() << ",\"swapCalls\":" << swap_count.load()
         << ",\"heldItems\":"<<held_items<<",\"iconEntries\":"<<client_gui::items::registered()<<",\"worldMarkers\":"<<(frame?frame->markers.size():0)
         << ",\"localItem\":\""<<(frame?frame->local_item:std::string{})<<"\""
         << ",\"aimingValid\":"<<(frame&&frame->aiming_valid?"true":"false")<<",\"aiming\":"<<(frame&&frame->aiming?"true":"false")
         << ",\"chamsEnabled\":"<<(client_gui::chams::enabled?"true":"false")<<",\"chamsCaptured\":"<<client_gui::chams::captured()<<",\"chamsBodyLists\":"<<(frame?frame->player_body_lists:0)<<",\"chamsArmorLists\":"<<(frame?frame->player_armor_lists:0)
         << ",\"f5Ready\":"<<(client_gui::perspective::ready.load()?"true":"false")<<",\"f5Sent\":"<<client_gui::perspective::sent.load()
         << ",\"skinEnabled\":"<<(client_gui::native_skins::enabled?"true":"false")<<",\"skinReady\":"<<(client_gui::native_skins::ready.load()?"true":"false")<<",\"skinBindings\":"<<client_gui::native_skins::bindings.load()<<",\"skinUploads\":"<<client_gui::native_skins::uploads.load()<<",\"skinRestores\":"<<client_gui::native_skins::restores.load()<<",\"skinMismatches\":"<<client_gui::native_skins::mismatches.load()<<",\"skinMaterialCount\":"<<(frame?frame->skin_textures.size():0)
         << ",\"skinSignatureMatches\":"<<client_gui::native_skins::signature_matches.load()<<",\"skinSignatureScanned\":"<<client_gui::native_skins::signature_scanned.load()
         << ",\"fastShootEnabled\":"<<(client_gui::fastshoot::enabled?"true":"false")<<",\"fastShootActive\":"<<(client_gui::fastshoot::active.load()?"true":"false")<<",\"fastShootOriginalRate\":"<<client_gui::fastshoot::original_rate.load()<<",\"fastShootLocalRate\":"<<client_gui::fastshoot::local_rate.load()
         << ",\"chamsPasses\":"<<client_gui::chams::passes()<<",\"chamsFailed\":"<<(client_gui::chams::failed.load()?"true":"false")
         << ",\"translateCalls\":" << translate_count.load() << ",\"axis\":" << preferred_axis.load()
         << ",\"movementBindingsValid\":"<<(movement_bindings_valid()?"true":"false")<<",\"movementOverrideActive\":"<<(movement_override_active()?"true":"false")<<",\"projectileProfileValid\":"<<(frame&&frame->ballistics.valid?"true":"false")<<",\"pingValid\":"<<(frame&&frame->ballistics.ping_valid?"true":"false")<<",\"projectileSpeedPerTick\":"<<(frame&&frame->ballistics.valid?frame->ballistics.speed_per_tick:0)<<",\"pingMs\":"<<(frame&&frame->ballistics.ping_valid?frame->ballistics.ping_ms:0)<<",\"pingMeasured\":"<<(frame&&frame->ballistics.ping_valid&&frame->ballistics.measured_ping?"true":"false")
         << ",\"metabolismValid\":"<<(frame&&frame->hud.status.valid?"true":"false")<<",\"handsPasses\":"<<client_gui::hands::passes()<<",\"hurtCancellations\":"<<hurt_cancel_count()
         << ",\"lootSlots\":"<<client_gui::fastloot::available.load()<< ",\"lootClicks\":"<<client_gui::fastloot::sent.load()<< ",\"lootConfirmed\":"<<client_gui::fastloot::confirmed.load()<< ",\"lootFailed\":"<<client_gui::fastloot::failed.load()
         << ",\"hitSoundReady\":"<<(client_gui::hit_feedback::source_ready.load()?"true":"false")<< ",\"hitSoundsPlayed\":"<<client_gui::hit_feedback::played.load()
         << ",\"hitEvents\":"<<client_gui::hit_feedback::events.load()<<",\"hitSoundFailures\":"<<client_gui::hit_feedback::play_failures.load()
         << ",\"hitSoundsActive\":"<<client_gui::hit_feedback::active_sounds()<<",\"hitSoundsCompleted\":"<<client_gui::hit_feedback::completed_sounds()
         << ",\"silentState\":"<<int(client_gui::aim::silent::state.load())<<",\"silentCaptured\":"<<client_gui::aim::silent::captured.load()<<",\"silentRedirected\":"<<client_gui::aim::silent::redirected.load()<<",\"silentRejected\":"<<client_gui::aim::silent::rejected.load()<<",\"silentTarget\":"<<client_gui::aim::silent::target_id.load()<<",\"silentEncoderKlass\":"<<client_gui::aim::silent::encoder_klass.load()
         << ",\"silentOriginalYaw\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_original.load()).yaw)<<",\"silentOriginalPitch\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_original.load()).pitch)
         << ",\"silentCenterYaw\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_center.load()).yaw)<<",\"silentCenterPitch\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_center.load()).pitch)
         << ",\"silentWrittenYaw\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_written.load()).yaw)<<",\"silentWrittenPitch\":"<<finite(client_gui::aim::silent::unpack(client_gui::aim::silent::last_written.load()).pitch)
         << ",\"silentOriginalBits\":"<<client_gui::aim::silent::last_original.load()<<",\"silentCenterBits\":"<<client_gui::aim::silent::last_center.load()<<",\"silentFirstOriginalBits\":"<<client_gui::aim::silent::first_original.load()<<",\"silentFirstCenterBits\":"<<client_gui::aim::silent::first_center.load()<<",\"silentCameraTick\":"<<client_gui::aim::silent::camera_tick.load()<<",\"silentEnabled\":"<<(client_gui::aim::silent::enabled.load()?"true":"false")
         << ",\"skinDirectRemap\":"<<(client_gui::native_skins::direct_remap.load()?"true":"false")
         << ",\"noRecoilEnabled\":"<<(client_gui::detail::no_recoil_on?"true":"false")<<",\"noRecoilReady\":"<<(client_gui::detail::recoil_ready.load()?"true":"false")
         << ",\"noRecoilCurvesReady\":"<<(client_gui::detail::recoil_curve_ready.load()?"true":"false")<<",\"noRecoilCurveFrames\":"<<client_gui::detail::recoil_curve_frames.load()
         << ",\"ambienceTimePreset\":"<<client_gui::ambience::time_preset<<",\"ambienceTimeReady\":"<<(client_gui::ambience::time_ready.load()?"true":"false")
         << ",\"autoSprintActive\":"<<(client_gui::movement_assist::sprinting.load()?"true":"false")
         << ",\"timerActive\":"<<(client_gui::timer::active.load()?"true":"false")<< ",\"timerMultiplier\":"<<client_gui::timer::multiplier<<",\"timerEnabled\":"<<(client_gui::timer::enabled?"true":"false")
         << ",\"noFallReady\":"<<(client_gui::nofall::ready.load()?"true":"false")<<",\"noFallResets\":"<<client_gui::nofall::resets.load()<< ",\"aimInputError\":"<<client_gui::aim::last_error()<< ",\"guiReady\":" << (client_gui::ready()?"true":"false") << ",\"guiOpen\":" << (client_gui::is_open()?"true":"false") << ",\"espBind\":" << client_gui::esp_bind() << ",\"error\":\"";
    for (char c : error) { if (c == '"' || c == '\\') file << '\\'; if (static_cast<unsigned char>(c) >= 32) file << c; }
    file << "\"}";
}

DWORD WINAPI worker(void*) {
    try {
        load_session();
        try{std::atomic_store(&latest_frame,sample());}
        catch(const std::exception& e){std::atomic_store(&latest_frame,std::shared_ptr<const Frame>{});log_line(std::string("initial sample: ")+e.what());}
        latency::start();client_gui::screen_walk::set_bridge(&update_screen_walk);install_hooks();
        log_line("hooks enabled");
        ULONGLONG last_status = 0;
        while (!stop_requested.load()) {
            silent_runtime::tick();
            std::string error;
            try { std::atomic_store(&latest_frame, sample()); }
            catch (const std::exception& e) { std::atomic_store(&latest_frame, std::shared_ptr<const Frame>{}); error = e.what(); }
            if (GetTickCount64() - last_status >= 1000) { save_status(error); last_status = GetTickCount64(); }
            Sleep(20);
        }
    } catch (const std::exception& e) { log_line(std::string("error: ") + e.what()); save_status(e.what()); }
    silent_runtime::stop();latency::stop();drawing_enabled.store(false);
    stop_requested.store(true);
    ULONGLONG gui_deadline = GetTickCount64() + 2000;
    while (client_gui::ready() && GetTickCount64() < gui_deadline) Sleep(10);
    client_gui::detach_input();
    remove_hooks();client_gui::fastloot::release();client_gui::screen_walk::release();update_game_effects(true);
    client_gui::hit_feedback::shutdown();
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
