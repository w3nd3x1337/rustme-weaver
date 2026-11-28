#pragma once
#include <windows.h>
#include <gl/GL.h>
#include "imgui.h"
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>
#include <array>
namespace client_gui::detail {
inline std::atomic<bool> recoil_curve_ready{false};
inline std::atomic<unsigned> recoil_curve_frames{0};
struct Event { HWND window; UINT message; WPARAM wparam; LPARAM lparam; };
extern std::mutex event_mutex;
extern std::vector<Event> events;
extern std::atomic<bool> menu_open, initialized;
extern std::atomic<WNDPROC> original_proc;
extern HWND game_window;
extern HGLRC game_context;
extern ImGuiContext* imgui_context;
extern std::atomic<bool>* enabled;
extern std::filesystem::path config_file;
extern std::string ini_file;
extern ImFont *regular, *bold;
extern ImFont* icons;
extern std::atomic<int> binding;
extern bool capture_binding, hud, array_list;
extern float line_width, esp_color[4];
extern bool settings_open[5];
extern bool arrows;
extern float arrow_size, arrow_radius, aim_fov;
extern int box_style, aim_part;
extern int aim_priority;
extern bool aim_multipoints;
extern float menu_blur;
extern bool esp_tags, aim_on,aim_draw_fov,aim_always;
extern bool esp_item_icon,esp_corners;
extern ImFont* esp_font;
extern float loaded_dpi;
extern float esp_icon_size;
extern float status_cold,status_hot;
extern float aim_smooth;
extern int theme_index;
inline constexpr unsigned module_count=34;
extern std::array<int,module_count> module_keys;
extern bool no_render,cancel_hurt,fullbright_on;
extern std::atomic<bool> no_recoil_on;
extern std::atomic<bool> recoil_ready,fullbright_ready;
extern int arrow_mode, zoom_mode, hud_size;
extern std::array<int,4> hud_sizes;
extern bool screen_walk_on,screen_walk_only_gui,aim_predict;
extern int aim_predict_mode;
extern float aim_predict_ms;
extern float tracer_width,zoom_strength,zoom_smoothing;
extern bool zoom_on,watermark_on,keybinds_on,status_on,targethud_on,keys_only_active;
void set_theme(int);
std::vector<std::string> active_modules();
extern bool esp_lines, menu_dim, color_choice_open;
extern int color_choice;
extern int cursor_increments;
extern bool cursor_released;
extern RECT saved_clip;
extern bool saved_clip_valid;
extern ImU32 blue;
inline constexpr ImU32 ink = IM_COL32(30,31,34,255);
inline constexpr ImU32 paper = IM_COL32(255,255,255,255);
struct Panel { const char* name; ImVec2 position; const char* items; bool expanded=true; };
extern Panel panels[7];
void save_config();
void load_config();
std::vector<std::string> named_configs();
bool save_named_config(const std::string& name,std::string& error);
bool load_named_config(const std::string& name,std::string& error);
std::string bind_name(int key);
LRESULT CALLBACK window_proc(HWND,UINT,WPARAM,LPARAM);
void process_events();
void update_cursor();
void chevron(ImDrawList*,ImVec2,bool,float,ImU32 color=ink);
void icon(ImDrawList*,ImVec2,int,float);
bool available(const std::string&);
bool active(const std::string&);
void toggle(const std::string&);
void render_menu();
void render_overlay();
void render_aim_settings(float scale);
}
