#pragma once
#include "client/modules/combat/silent.hpp"
#include <windows.h>
#include <atomic>

namespace client_gui::aim::silent {
inline std::atomic<bool> enabled{false};
enum class State { Searching,WaitingForShot,Ready,RestartRequired,Unsupported,Invalidated,Calibrating };
inline std::atomic<State> state{State::Searching};
inline std::atomic<unsigned> captured{0},redirected{0},rejected{0};
inline std::atomic<uint64_t> target_id{0},version{0},packed_angles{0},expires{0};
inline std::atomic<uint64_t> camera_angles{0},camera_tick{0},last_original{0},last_center{0},last_written{0};
inline std::atomic<uint64_t> first_original{0},first_center{0};
inline std::atomic<uint64_t> encoder_klass{0};
inline uint64_t pack(Angles value){uint64_t bits{};std::memcpy(&bits,&value,8);return bits;}
inline Angles unpack(uint64_t bits){Angles value{};std::memcpy(&value,&bits,8);return value;}
inline void clear(){expires.store(0,std::memory_order_release);target_id.store(0,std::memory_order_relaxed);}
inline void set_enabled(bool on){enabled.store(on,std::memory_order_release);if(!on)clear();}
inline void publish(const std::optional<Solution>& solution){
    if(!solution){clear();return;}
    uint64_t bits{};static_assert(sizeof(Angles)==8);std::memcpy(&bits,&solution->angles,8);
    version.fetch_add(1,std::memory_order_acq_rel);
    packed_angles.store(bits,std::memory_order_relaxed);target_id.store(solution->target,std::memory_order_relaxed);
    expires.store(GetTickCount64()+80,std::memory_order_relaxed);version.fetch_add(1,std::memory_order_release);
}
inline bool current(Angles& angles){
    if(!enabled.load(std::memory_order_acquire))return false;
    for(unsigned attempt=0;attempt<3;++attempt){
        auto before=version.load(std::memory_order_acquire);if(before&1)continue;
        auto until=expires.load(std::memory_order_acquire),bits=packed_angles.load(std::memory_order_relaxed),target=target_id.load(std::memory_order_relaxed);
        if(version.load(std::memory_order_acquire)!=before)continue;
        if(!until||!target||GetTickCount64()>until)return false;
        std::memcpy(&angles,&bits,8);return std::isfinite(angles.yaw)&&std::isfinite(angles.pitch)&&std::abs(angles.pitch)<=90;
    }
    return false;
}
inline const char* status_text(){
    if(!enabled.load(std::memory_order_acquire))return "Silent: disabled";
    switch(state.load()){
    case State::Ready:return "Silent: shot serialization connected";
    case State::RestartRequired:return "Silent: restart game before shot methods compile";
    case State::Unsupported:return "Silent: JVM method layout not supported";
    case State::Invalidated:return "Silent: method changed, interception stopped";
    case State::Calibrating:return "Silent: recording shot angles";
    case State::WaitingForShot:return "Silent: waiting for shot classes";
    default:return "Silent: locating shot serializer";
    }
}
}
