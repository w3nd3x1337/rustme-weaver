#pragma once
#include <array>
#include <string>
#include <atomic>
namespace client_gui::chams {
inline bool enabled=false;
inline bool through_walls=true;
inline int style=0;
inline float opacity=.65f,speed=1;
inline std::atomic<bool> failed{false};
// Starts a verified live-player scope; this never changes OpenGL state.
void capture(const std::array<double,16>& model,const std::array<double,16>& projection,const std::array<int,4>& viewport,double width,double height,double depth);
// Called only for display-list IDs resolved from the player/armor model objects.
void capture_list(unsigned list);
void before_translation();
void finish();
void cancel();
void shutdown();
unsigned passes();
unsigned captured();
const std::string& error();
}
