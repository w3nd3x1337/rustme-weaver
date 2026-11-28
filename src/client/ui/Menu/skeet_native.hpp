#pragma once
struct ImGuiIO;
namespace client_gui::skeet_native {
void load_assets(ImGuiIO &, float);
void draw(float);
void release();
void draw_player_preview(float,float,float);
void draw_item_preview(float,float,float);
bool item_preview_ready();
bool control_bounds(const char *, int, float[4]);
bool cards_fit_content();
void select_category(int);
void select_module(int, int);
} // namespace client_gui::skeet_native
