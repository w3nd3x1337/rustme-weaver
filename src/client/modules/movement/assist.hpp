#pragma once
#include <atomic>
namespace client_gui::movement_assist {
inline bool auto_sprint=false;
inline std::atomic<bool> sprinting{false};
}
