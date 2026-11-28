#pragma once
#include "imgui.h"
#include <string>
namespace client_gui::umbrella {
void load_assets(ImGuiIO&,float dpi);
bool fonts_dirty();
float debug_visibility();
ImU32 theme_accent();
int selected_theme();
ImVec4 custom_accent();
void set_theme(int index,ImVec4 custom);
void draw(float dpi);
void tick();
ImFont* hud_font(float pixels);
ImVec2 draw_binds_island(float dpi,bool editing,ImVec2& position);
struct HudRow {const char* name;const char* value;float active=1;};
enum class HudIcon {Status,Target,Modules};
ImVec2 hud_island(float dpi,int size,ImVec2 position,const char* title,HudIcon icon,const HudRow* rows,int count,bool draw=true);
ImVec2 draw_watermark(float dpi,const char* user,double ping,double bps,unsigned session_seconds,ImVec2& position);
void release();
void demo(bool enabled);
void debug_select(const char* module);
void debug_scale(int percent);
bool verify_fonts();
ImVec4 debug_bounds(const char* id);
}
