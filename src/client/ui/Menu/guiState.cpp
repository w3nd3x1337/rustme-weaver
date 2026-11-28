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

namespace client_gui::detail {
std::mutex event_mutex;
std::vector<Event> events;
std::atomic<bool> menu_open{false}, initialized{false};
std::atomic<WNDPROC> original_proc{nullptr};
HWND game_window{};
HGLRC game_context{};
ImGuiContext* imgui_context{};
std::atomic<bool>* enabled{};
std::filesystem::path config_file;
std::string ini_file;
ImFont *regular{}, *bold{};
ImFont* icons{};
std::atomic<int> binding{VK_MBUTTON};
bool capture_binding{}, hud = true, array_list = true;
float line_width = 1.5f;
float esp_color[4]{0.15f, 1.0f, 0.55f, 1.0f};
bool settings_open[5]{};
bool arrows=true;
float arrow_size=12,arrow_radius=90,aim_fov=60;
int box_style=0,aim_part=0;
int aim_priority=1;
bool aim_multipoints=true;
float menu_blur=.30f;
bool esp_tags=true,aim_on=false,aim_draw_fov=false,aim_always=false;
bool esp_item_icon=true,esp_corners=false;
ImFont* esp_font=nullptr;
float esp_icon_size=36;
float status_cold=0,status_hot=40;
float aim_smooth=8;
int theme_index=1;
std::array<int,module_count> module_keys{VK_MBUTTON,0,0,0,0,'C',0,0,0,0};
bool no_render=false,cancel_hurt=true,fullbright_on=false;
std::atomic<bool> no_recoil_on{false};
std::atomic<bool> recoil_ready{false},fullbright_ready{false};
int arrow_mode=0,zoom_mode=0,hud_size=1;
std::array<int,4> hud_sizes{1,1,1,1};
bool screen_walk_on=true,screen_walk_only_gui=true,aim_predict=true;
int aim_predict_mode=0;float aim_predict_ms=0;
float tracer_width=1.5f,zoom_strength=4,zoom_smoothing=.2f;
bool zoom_on=false,watermark_on=true,keybinds_on=true,status_on=true,targethud_on=true,keys_only_active=false;
ImU32 blue=IM_COL32(30,65,235,255);
bool esp_lines = true, menu_dim = false, color_choice_open = false;
int color_choice = 0;
int cursor_increments{};
bool cursor_released{};
RECT saved_clip{};
bool saved_clip_valid{};

}
