#pragma once
#include <atomic>
#include <optional>
#include <cstdint>
#include <algorithm>
namespace client_gui::perspective {
inline std::atomic<unsigned> requests{0},sent{0};
inline std::atomic<bool> ready{false};
// Current build: observed unconsumed movement counters encode 1 as 1<<26.
inline std::optional<uint32_t> queue_counter(uint32_t raw,unsigned presses){
 uint32_t value=(raw>>26)|(raw<<6);if(value>16||presses>8)return std::nullopt;
 value=std::min(16u,value+presses);return (value<<26)|(value>>6);
}
inline void request(){unsigned value=requests.load();while(value<8&&!requests.compare_exchange_weak(value,value+1)){}}
}
