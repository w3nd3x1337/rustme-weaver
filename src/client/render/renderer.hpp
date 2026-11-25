#include "client/modules/visuals/health.hpp"
#pragma once
#include <windows.h>
#include <atomic>
#include <filesystem>
#include <array>
#include <vector>
#include <string>
#include "imgui.h"

namespace client_gui {
bool begin_frame(HDC dc, const std::filesystem::path& directory, std::atomic<bool>& esp_enabled);
void end_frame();
bool draw_box(const std::array<double,16>& modelview, const std::array<double,16>& projection, const std::array<int,4>& viewport, double width, double height, double depth,const std::string& name={},const std::string& item={},int ammo=-1,Health health={});
void shutdown();
void detach_input();
bool ready();
bool is_open();
void set_open(bool value);
int esp_bind();
struct ArrowTarget { float x{}, z{},screen_x{},screen_y{};bool projected=false; };
void release_arrow_texture();bool arrow_texture_ready();
bool tracer_endpoint(const ArrowTarget&,ImVec2 display,ImVec2& end);
unsigned draw_arrows(const std::vector<ArrowTarget>& targets);
ArrowTarget world_direction(const std::array<double,16>& matrix,double x,double z);
}
