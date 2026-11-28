#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <vector>
#include <string>
#include "client/modules/display/hud.hpp"
#include "client/modules/visuals/health.hpp"
#include "client/modules/visuals/world_esp.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/combat/prediction.hpp"
namespace internal_client {
using Address=uintptr_t;
struct Vec3 { double x{}, y{}, z{}; };
struct Entity { Address address{}; Vec3 min, max; std::string name; std::string item; int ammo{-1}; client_gui::Health health; };
struct WorldMarker {Address address{};Vec3 position;client_gui::world_esp::Kind kind{};std::string identifier;std::string owner;};
struct Frame {
    std::array<Vec3, 2> origins;
    std::vector<Entity> entities;
    std::vector<WorldMarker> markers;
    std::string skin_weapon;
    std::vector<unsigned> skin_textures;
    std::vector<unsigned> player_model_lists;
    unsigned player_body_lists{},player_armor_lists{};
    unsigned total{}, failed{};
    std::array<double,16> camera_matrix{};
    std::array<double,16> projection_matrix{};
    std::array<int,4> viewport{};
    Address world{},weapon_profile{};
    std::string local_item;
    bool camera_valid{};
    bool aiming{},aiming_valid{};
    client_gui::display::Data hud;
    bool screen_open{};bool input_valid{};float mouse_sensitivity=.5f,base_fov=90;bool invert_mouse{};
    ULONGLONG sample_tick{};client_gui::prediction::Ballistics ballistics;
};
struct Session {
    DWORD pid{};
    Address loot_widget{},loot_slot{},widget_base{},container_model{},player_inventory{},hit_marker{},hit_marker_kind{},hit_marker_object{},timer{}, minecraft{}, klass_base{}, array_list{}, bounds{}, renderer{}, entity_base{};
    unsigned klass_shift{}, oop_shift{}, list_size{}, list_data{};
    unsigned mirror_offset=0x70,super_offset=0x50,pool_offset=0x168,name_index_offset=0x19A;
    Address boxed_integer{},boxed_long{};
    Address camera{},direct_float{},direct_int{},string_class{},profile_class{};
    Address metabolism_holder{},metabolism_state{},metabolism{};
    Address chat{},general_settings{},float_node{},boxed_float{},boolean_node{},boxed_boolean{};
    Address app{},settings{},main_settings{},key_category{},key_node{},key_binding{},gui_container{},fire_holder{},fire_profile{},network_info{};
    Address item_stack{},nbt_compound{},nbt_map{},nbt_string{},nbt_int{};
};

extern HMODULE module_handle;
extern std::atomic<bool> running,stop_requested,drawing_enabled;
extern std::atomic<unsigned> rendered_last_frame,swap_count,translate_count;
extern std::atomic<int> preferred_axis;
extern std::atomic<bool> weapon_recoil_requested,weapon_fast_requested;
extern std::atomic<float> weapon_fast_multiplier;
extern std::atomic<int> weapon_fast_burst;
extern std::atomic<uint64_t> weapon_effect_us,weapon_effect_max_us;
extern std::atomic<unsigned> weapon_profile_count;
extern std::atomic<uint64_t> weapon_profile_scan_cursor;
extern std::filesystem::path directory;
extern std::shared_ptr<const Frame> latest_frame;
extern Session session;
void load_session();
#ifdef WEAVER_LIVE_READ_TEST
std::shared_ptr<const Frame> read_only_sample(const std::filesystem::path&,DWORD);
#endif
client_gui::fastloot::Context loot_context();
bool loot_bindings_ready();
std::shared_ptr<const Frame> sample();
void refresh_camera(Frame&);
bool camera_capture_target(const float*);
void update_game_effects(bool restore=false);
void update_weapon_effects(Address profile,bool restore=false);
void update_screen_walk(bool menu,bool text,bool capture,bool focused);
bool movement_bindings_valid();bool movement_override_active();
void log_line(const std::string&);
}
