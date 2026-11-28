#pragma once
#include "client/modules/combat/silent.hpp"
#include <windows.h>
#include <atomic>
#include <array>

namespace client_gui::aim::silent {
inline std::atomic<bool> enabled{false};
inline std::atomic<uint64_t> reset_epoch{0};
enum class State { Searching,WaitingForShot,Ready,RestartRequired,Unsupported,Invalidated,Calibrating };
inline std::atomic<State> state{State::Searching};
inline std::atomic<unsigned> captured{0},redirected{0},rejected{0};
inline std::atomic<uint64_t> target_id{0},version{0},packed_angles{0},expires{0};
inline std::atomic<uintptr_t> burst_target{0};
inline std::atomic<uint64_t> camera_angles{0},camera_tick{0},last_original{0},last_center{0},last_written{0};
inline std::atomic<uint64_t> first_original{0},first_center{0};
inline std::atomic<uint64_t> encoder_klass{0};
inline std::atomic<unsigned> constructed{0},early_redirected{0};
inline std::atomic<uint64_t> serialized_angles{0};
inline std::atomic<uint64_t> construction_original{0},last_shot_target{0};
inline std::atomic<uint64_t> weapon_revision{0},weapon_stream{0},weapon_revision_tick{0};
inline std::array<std::atomic<uintptr_t>,64> received_profiles{};
inline std::atomic<unsigned> received_profile_count{0},profile_hook_state{0};
enum class ReadStatus {Ready,Disabled,Missing,Expired,Busy,Invalid};
enum class ClearReason {Explicit,Disabled,Inactive,NoControl,NoCandidate,Backend,NoVisibilityData};
inline std::atomic<ClearReason> clear_reason{ClearReason::Explicit},last_skip_clear_reason{ClearReason::Explicit};
inline std::atomic<unsigned> skipped_disabled{0},skipped_missing{0},skipped_expired{0},skipped_busy{0},skipped_invalid{0},skipped_inactive{0},write_failures{0};
inline uint64_t pack(Angles value){uint64_t bits{};std::memcpy(&bits,&value,8);return bits;}
inline Angles unpack(uint64_t bits){Angles value{};std::memcpy(&value,&bits,8);return value;}
inline void clear(ClearReason reason=ClearReason::Explicit){clear_reason.store(reason,std::memory_order_relaxed);expires.store(0,std::memory_order_release);target_id.store(0,std::memory_order_relaxed);burst_target.store(0,std::memory_order_relaxed);}
inline void set_enabled(bool on){enabled.store(on,std::memory_order_release);if(!on){reset_epoch.fetch_add(1);clear(ClearReason::Disabled);}}
inline void publish(const std::optional<Solution>& solution,unsigned lifetime_ms=80){
    if(!solution){clear_reason.store(ClearReason::NoCandidate);expires.store(0,std::memory_order_release);target_id.store(0,std::memory_order_relaxed);return;}
    uint64_t bits{};static_assert(sizeof(Angles)==8);std::memcpy(&bits,&solution->angles,8);
    version.fetch_add(1,std::memory_order_acq_rel);
    packed_angles.store(bits,std::memory_order_relaxed);target_id.store(solution->target,std::memory_order_relaxed);
    expires.store(GetTickCount64()+std::clamp(lifetime_ms,20u,180u),std::memory_order_relaxed);version.fetch_add(1,std::memory_order_release);
}
inline ReadStatus read_current(Angles& angles){
    if(!enabled.load(std::memory_order_acquire))return ReadStatus::Disabled;
    for(unsigned attempt=0;attempt<3;++attempt){
        auto before=version.load(std::memory_order_acquire);if(before&1)continue;
        auto until=expires.load(std::memory_order_acquire),bits=packed_angles.load(std::memory_order_relaxed),target=target_id.load(std::memory_order_relaxed);
        if(version.load(std::memory_order_acquire)!=before)continue;
        if(!until||!target)return ReadStatus::Missing;
        if(GetTickCount64()>until)return ReadStatus::Expired;
        std::memcpy(&angles,&bits,8);
        if(!std::isfinite(angles.yaw)||!std::isfinite(angles.pitch)||std::abs(angles.pitch)>90)return ReadStatus::Invalid;
        return enabled.load(std::memory_order_acquire)?ReadStatus::Ready:ReadStatus::Disabled;
    }
    return ReadStatus::Busy;
}
inline bool current(Angles& angles){return read_current(angles)==ReadStatus::Ready;}
inline const char* status_text(){
    if(!enabled.load(std::memory_order_acquire))return "Silent: выключен";
    switch(state.load()){
    case State::Ready:return "Silent: подключён";
    case State::RestartRequired:return "Silent: требуется перезапуск игры";
    case State::Unsupported:return "Silent: сборка игры не поддерживается";
    case State::Invalidated:return "Silent: требуется повторное подключение";
    case State::Calibrating:return "Silent: проверка направления выстрела";
    case State::WaitingForShot:return "Silent: ожидается оружие";
    default:return "Silent: подключение выстрела";
    }
}
}
