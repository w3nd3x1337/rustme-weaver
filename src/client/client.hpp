#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <vector>
#include <string>
#include "client/modules/display/hud.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/combat/prediction.hpp"
namespace internal_client {
using Address=uintptr_t;
struct Vec3 { double x{}, y{}, z{}; };
struct Entity { Address address{}; Vec3 min, max; std::string name,item; int ammo{-1}; };
struct Frame {
    std::array<Vec3, 2> origins;
    std::vector<Entity> entities;
    unsigned total{}, failed{};
    std::array<double,16> camera_matrix{};
    std::array<double,16> projection_matrix{};
    std::array<int,4> viewport{};
    Address world{};
    bool camera_valid{};
    Address camera_view_buffer{};
    bool screen_open{};
    client_gui::display::Data hud;
    bool input_valid{};float mouse_sensitivity=.5f,base_fov=90;bool invert_mouse{};
    ULONGLONG sample_tick{};client_gui::prediction::Ballistics ballistics;
};
struct Session {
    DWORD pid{};unsigned layout_version{};
    Address sprite_cache_owner{},sprite_cache{},resource_location{},sprite{},sprite_holder{},linked_entry{};
    Address loot_widget{},loot_slot{},widget_base{},container_model{},player_inventory{},timer{};
    Address item_stack{},nbt_compound{},nbt_map{},nbt_string{},nbt_int{};
    Address minecraft{}, klass_base{}, array_list{}, bounds{}, renderer{}, entity_base{};
    unsigned klass_shift{}, oop_shift{}, list_size{}, list_data{};
    Address camera{},direct_float{},direct_int{},string_class{},profile_class{};
    Address metabolism_holder{},metabolism_state{},metabolism{};
    Address chat{},general_settings{},float_node{},boxed_float{},boolean_node{},boxed_boolean{};
    Address app{},settings{},main_settings{},key_category{},key_node{},key_binding{},gui_container{},fire_holder{},fire_profile{},network_info{};
};

extern HMODULE module_handle;
extern std::atomic<bool> running,stop_requested,drawing_enabled;
extern std::atomic<unsigned> rendered_last_frame,swap_count,translate_count;
extern std::atomic<int> preferred_axis;
extern std::filesystem::path directory;
extern std::shared_ptr<const Frame> latest_frame;
extern Session session;
void load_session();
bool resolve_item_icon(const std::string&,client_gui::items::Icon&);
client_gui::fastloot::Context loot_context();
std::shared_ptr<const Frame> sample();
void refresh_camera(Frame&);
void update_game_effects(bool restore=false);
void update_screen_walk(bool menu,bool text,bool capture,bool focused);
bool movement_bindings_valid();bool movement_override_active();
void log_line(const std::string&);
}
