#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/movement/freecam.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/game/layout.hpp"
#include "client/hooks/hooks.hpp"
#include "client/render/renderer.hpp"
#include <gl/GL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <unordered_set>
#include <cstring>
#include <unordered_map>
#include "client/modules/movement/screenwalk.hpp"
#include "client/game/latency.hpp"
#include "client/ui/Menu/guiState.hpp"

namespace internal_client {
using layout::field;using layout::Role;
bool safe_copy(void* destination, const void* source, size_t size) noexcept {
    __try { memcpy(destination, source, size); return true; }
    __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}

template<class T> T read(Address address) {
    T value{};
    if (address < 0x10000 || !safe_copy(&value, reinterpret_cast<const void*>(address), sizeof(T))) throw std::runtime_error("unreadable object");
    return value;
}

Address oop(Address field) { return static_cast<Address>(read<uint32_t>(field)) << session.oop_shift; }
Address klass(Address object) { if (!object) throw std::runtime_error("null object"); return session.klass_base + (static_cast<Address>(read<uint32_t>(object + 8)) << session.klass_shift); }
void require_type(Address object, Address expected) { if (klass(object) != expected) throw std::runtime_error("object type mismatch"); }
Address mirror(Address type) {
    Address object = read<Address>(read<Address>(type + 0x70));
    if (read<Address>(object + 16) != type) throw std::runtime_error("class mirror mismatch");
    return object;
}

std::string property(const std::string& json, const std::string& key) {
    size_t p = json.find('"' + key + '"');
    if (p == std::string::npos || (p = json.find(':', p)) == std::string::npos) throw std::runtime_error("missing session property: " + key);
    p = json.find_first_not_of(" \r\n\t", p + 1);
    if (p == std::string::npos) throw std::runtime_error("truncated session property");
    bool quoted = json[p] == '"';
    size_t begin = p + (quoted ? 1 : 0), end = quoted ? json.find('"', begin) : json.find_first_of(",}\r\n\t ", begin);
    if (end == std::string::npos) throw std::runtime_error("truncated session value");
    return json.substr(begin, end - begin);
}

void load_session() {
    std::ifstream file(directory / L"session.json", std::ios::binary);
    std::string json((std::istreambuf_iterator<char>(file)), {});
    if (!file || json.empty()) throw std::runtime_error("session.json missing");
    auto number = [&](const char* key) { return std::stoull(property(json, key), nullptr, 0); };
    auto optional_number=[&](const char* key)->Address{try{return number(key);}catch(...){return 0;}};
    session.loot_widget=optional_number("lootWidgetKlass");
    session.loot_slot=optional_number("lootSlotKlass");
    session.widget_base=optional_number("widgetBaseKlass");
    session.container_model=optional_number("containerModelKlass");
    session.player_inventory=optional_number("playerInventoryKlass");
    session.timer=optional_number("timerKlass");
    session.sprite_cache_owner=optional_number("spriteCacheOwnerKlass");
    session.sprite_cache=optional_number("spriteCacheKlass");
    session.resource_location=optional_number("resourceLocationKlass");
    session.sprite=optional_number("spriteKlass");
    session.sprite_holder=optional_number("spriteHolderKlass");
    session.linked_entry=optional_number("linkedEntryKlass");
    session.layout_version=static_cast<unsigned>(optional_number("layoutVersion"));
    session.pid = static_cast<DWORD>(number("processId"));
    if (session.pid != GetCurrentProcessId()) throw std::runtime_error("session belongs to another process");
    session.minecraft = number("minecraftKlass"); session.klass_base = number("klassBase");
    session.array_list = number("arrayListKlass"); session.bounds = number("boundsKlass");
    session.renderer = number("renderManagerKlass"); session.entity_base = number("entityBaseKlass");
    session.camera=number("cameraKlass");session.direct_float=number("directFloatBufferKlass");
    session.direct_int=number("directIntBufferKlass");session.string_class=number("stringKlass");session.profile_class=number("profileKlass");
    session.metabolism_holder=number("metabolismHolderKlass");session.metabolism_state=number("metabolismStateKlass");session.metabolism=number("metabolismKlass");
    session.app=number("appKlass");session.settings=number("settingsKlass");session.main_settings=number("mainSettingsKlass");session.key_category=number("keyCategoryKlass");session.key_node=number("keyNodeKlass");session.key_binding=number("keyBindingKlass");session.gui_container=number("guiContainerKlass");session.fire_holder=number("fireHolderKlass");session.fire_profile=number("fireProfileKlass");session.network_info=number("networkInfoKlass");
    session.item_stack=number("itemStackKlass");session.nbt_compound=number("nbtCompoundKlass");session.nbt_map=number("nbtMapKlass");session.nbt_string=number("nbtStringKlass");session.nbt_int=number("nbtIntKlass");
    session.chat=number("chatKlass");session.general_settings=number("generalSettingsKlass");session.float_node=number("floatNodeKlass");session.boxed_float=number("boxedFloatKlass");session.boolean_node=number("booleanNodeKlass");session.boxed_boolean=number("boxedBooleanKlass");
    session.klass_shift = static_cast<unsigned>(number("klassShift")); session.oop_shift = static_cast<unsigned>(number("oopShift"));
    session.list_size = static_cast<unsigned>(number("arrayListSize")); session.list_data = static_cast<unsigned>(number("arrayListData"));
    if (session.klass_shift > 3 || session.oop_shift > 3 || session.list_size > 256 || session.list_data > 256) throw std::runtime_error("unsupported session layout");
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) throw std::runtime_error("cannot validate process creation time");
    ULARGE_INTEGER time{}; time.LowPart = creation.dwLowDateTime; time.HighPart = creation.dwHighDateTime;
    if (time.QuadPart + 504911232000000000ULL != std::stoull(property(json, "processStartUtcTicks"))) throw std::runtime_error("session belongs to an earlier process instance");
}

bool is_entity(Address object) {
    Address current = klass(object);
    for (unsigned depth = 0; current && depth < 32; ++depth) {
        if (current == session.entity_base) return true;
        current = read<Address>(current + 0x50);
    }
    return false;
}

std::vector<Address> read_list(Address object) {
    require_type(object, session.array_list);
    uint32_t size = read<uint32_t>(object + session.list_size);
    if (size > 8192) throw std::runtime_error("list is too large");
    Address array = oop(object + session.list_data);
    uint32_t capacity = read<uint32_t>(array + 12);
    if (size > capacity || capacity > 1000000) throw std::runtime_error("invalid list capacity");
    std::vector<uint32_t> raw(size);
    if (size && !safe_copy(raw.data(), reinterpret_cast<void*>(array + 16), size * 4)) throw std::runtime_error("unreadable reference array");
    if (read<uint32_t>(object + session.list_size) != size || oop(object + session.list_data) != array) throw std::runtime_error("list changed during read");
    std::vector<Address> result; result.reserve(size);
    for (uint32_t value : raw) result.push_back(static_cast<Address>(value) << session.oop_shift);
    return result;
}

namespace {
bool inherits(Address object,Address expected) {
    if(!object||!expected)return false;
    Address type=klass(object);
    for(unsigned depth=0;type&&depth<32;++depth){if(type==expected)return true;type=read<Address>(type+0x50);}
    return false;
}
}
client_gui::fastloot::Context loot_context() {
    client_gui::fastloot::Context result;
    if(!session.pid)return result;
    try {
        Address mc=oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78));require_type(mc,session.minecraft);
        Address screen=oop(mc+field(Role::Minecraft,0x98));
        if(!inherits(screen,session.gui_container))return result;
        Address local=oop(mc+field(Role::Minecraft,0x7C));if(!is_entity(local))return result;
        Address own=oop(local+field(Role::Player,0x2EC));require_type(own,session.player_inventory);
        Address model=oop(screen+field(Role::GuiContainer,0x84));if(!inherits(model,session.container_model))return result;
        auto slots=read_list(oop(model+field(Role::Container,0x2C)));
        std::unordered_set<Address> source;
        for(Address slot:slots)if(inherits(slot,session.loot_slot)&&oop(slot+0x1C)!=own)source.insert(slot);
        if(source.empty())return result;
        RECT client{};if(!GetClientRect(client_gui::detail::game_window,&client)||client.right<=0||client.bottom<=0)return result;
        std::vector<Address> nodes;
        unsigned screen_size=read<unsigned>(klass(screen)+0x108);
        if(screen_size<16||screen_size>8192)return result;
        for(unsigned offset=12;offset+4<=screen_size;offset+=4) {
            try {
                Address child=oop(screen+offset);if(!child)continue;
                if(inherits(child,session.widget_base))nodes.push_back(child);
                else if(klass(child)==session.array_list) {
                    auto children=read_list(child);
                    for(Address widget:children)if(widget&&inherits(widget,session.widget_base)&&nodes.size()<2048)nodes.push_back(widget);
                }
            }catch(...){}
            if(nodes.size()>=2048)break;
        }
        std::unordered_set<Address> seen;
        for(size_t i=0;i<nodes.size()&&i<2048;++i) {
            Address widget=nodes[i];if(!widget||!seen.insert(widget).second||!inherits(widget,session.widget_base))continue;
            try {
                auto children=read_list(oop(widget+field(Role::Widget,0x8C)));
                if(nodes.size()+children.size()<=2048)nodes.insert(nodes.end(),children.begin(),children.end());
            }catch(...){}
            if(klass(widget)!=session.loot_widget)continue;
            Address callback=oop(widget+field(Role::LootWidget,0xA8));if(!callback||oop(callback+0x10)!=screen)continue;
            Address slot=oop(callback+0xC);if(!source.count(slot))continue;
            Address stack=oop(widget+field(Role::LootWidget,0xB0));if(!stack)continue;require_type(stack,session.item_stack);
            if(stack==oop(mirror(session.item_stack)+field(Role::ItemStackStatic,0x74)))continue;
            float scale=read<float>(widget+field(Role::Widget,0xC)),x=read<float>(widget+field(Role::Widget,0x24)),y=read<float>(widget+field(Role::Widget,0x20));
            if(!std::isfinite(scale)||scale<.5f||scale>8||!std::isfinite(x)||!std::isfinite(y))continue;
            double px=(x+17.5)*scale,py=(y+17.5)*scale;
            if(px<0||py<0||px>=client.right||py>=client.bottom)continue;
            result.targets.push_back({slot,static_cast<int>(std::lround(px)),static_cast<int>(std::lround(py)),stack});
        }
        if(oop(mc+field(Role::Minecraft,0x98))!=screen||oop(screen+field(Role::GuiContainer,0x84))!=model)return {};
        result.screen=screen;
    }catch(...){return {};}
    return result;
}

std::string java_string(Address name) {
    require_type(name,session.string_class);
    unsigned coder=read<unsigned char>(name+0x10);
    if(coder>1)throw std::runtime_error("unsupported string coder");
    Address bytes=oop(name+0x14);unsigned count=read<uint32_t>(bytes+12);
    if(count==0||count>256||(coder&&count%2))throw std::runtime_error("invalid player name length");
    std::vector<unsigned char> raw(count);
    if(!safe_copy(raw.data(),reinterpret_cast<void*>(bytes+16),count))throw std::runtime_error("unreadable player name");
    std::wstring wide;
    for(unsigned i=0;i<count;i+=coder?2:1) {
        wchar_t value=coder?static_cast<wchar_t>(raw[i]|(static_cast<unsigned>(raw[i+1])<<8)):raw[i];
        if(value<32||value==127)throw std::runtime_error("control character in player name");
        wide.push_back(value);
    }
    int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),nullptr,0,nullptr,nullptr);
    if(size<=0)throw std::runtime_error("invalid name encoding");
    std::string result(size,0);WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),result.data(),size,nullptr,nullptr);return result;
}


bool resolve_item_icon(const std::string& name,client_gui::items::Icon& icon) {
    if(!session.pid||!session.sprite_cache_owner||name.empty())return false;
    try {
        Address owner=mirror(session.sprite_cache_owner);
        Address cache=oop(owner+field(Role::SpriteOwnerStatic,0x7C));require_type(cache,session.sprite_cache);
        Address map=oop(cache+field(Role::SpriteCache,0x10));
        unsigned size=read<unsigned>(map+0x14),revision=read<unsigned>(map+0x18);
        if(size>4096)return false;
        Address node=oop(map+0x34);
        const std::string path="textures/gui/icons/"+name+".png";
        for(unsigned i=0;node&&i<size;++i) {
            require_type(node,session.linked_entry);
            Address key=oop(node+0x10);require_type(key,session.resource_location);
            if(java_string(oop(key+0x10))==path) {
                Address holder=oop(node+0x14);require_type(holder,session.sprite_holder);
                Address sprite=oop(holder+0xC);require_type(sprite,session.sprite);
                client_gui::items::Icon candidate{read<unsigned>(sprite+field(Role::Sprite,0xC)),read<float>(sprite+field(Role::Sprite,0x18)),read<float>(sprite+field(Role::Sprite,0x14)),read<float>(sprite+field(Role::Sprite,0x1C)),read<float>(sprite+field(Role::Sprite,0x10))};
                if(!candidate.atlas||!std::isfinite(candidate.u0)||!std::isfinite(candidate.v0)||!std::isfinite(candidate.u1)||!std::isfinite(candidate.v1)||candidate.u0<0||candidate.v0<0||candidate.u1>1||candidate.v1>1||candidate.u0>=candidate.u1||candidate.v0>=candidate.v1)return false;
                if(oop(owner+field(Role::SpriteOwnerStatic,0x7C))!=cache||oop(cache+field(Role::SpriteCache,0x10))!=map||read<unsigned>(map+0x18)!=revision||oop(node+0x14)!=holder||oop(holder+0xC)!=sprite)return false;
                icon=candidate;return true;
            }
            node=oop(node+0x20);
        }
    }catch(...){}
    return false;
}

std::string player_name(Address object){Address profile=oop(object+field(Role::Player,0x2C8));require_type(profile,session.profile_class);return java_string(oop(profile+0x14));}

// Чтение предмета в руке из снапшота игры (из game.cpp).
// Зависит от хелперов проекта: read<T>, oop, klass, require_type, java_string, safe_copy.
// Смещения — под сборку клиента RustMe от 2026-11-20, см. README.

// Ключи NBT сравниваем побайтово: имя предмета читается каждый кадр для каждой сущности,
// и лишние выделения памяти тут не нужны.
bool key_is(Address name,const char* text,unsigned length) {
    if(!name||klass(name)!=session.string_class)return false;
    if(read<unsigned char>(name+0x10))return false;
    Address bytes=oop(name+0x14);
    if(read<uint32_t>(bytes+12)!=length)return false;
    for(unsigned i=0;i<length;++i)if(read<unsigned char>(bytes+16+i)!=static_cast<unsigned char>(text[i]))return false;
    return true;
}

// Предмет в руке: ItemStack лежит в самой сущности, а рустовый тип и патроны — в его NBT.
// Ванильное описание предмета для всех рустовых вещей одно и то же, поэтому идёт только NBT.
void read_held_item(Address object,Entity& entity) {
    entity.item.clear();entity.ammo=-1;
    Address stack=oop(object+field(Role::Player,0x2E8));
    if(!stack)return;
    require_type(stack,session.item_stack);
    if(stack==oop(mirror(session.item_stack)+field(Role::ItemStackStatic,0x74)))return;
    Address compound=oop(stack+field(Role::ItemStack,0x34));
    if(!compound)return;
    require_type(compound,session.nbt_compound);
    Address map=oop(compound+0xC);
    require_type(map,session.nbt_map);
    Address keys=oop(map+0x28),values=oop(map+0x2C);
    if(!keys||!values)return;
    unsigned length=read<uint32_t>(keys+12);
    if(length!=read<uint32_t>(values+12)||length>4096)return;
    unsigned revision=read<unsigned>(map+0x18);
    Entity candidate;
    for(unsigned i=0;i<length&&(candidate.item.empty()||candidate.ammo<0);++i) {
        Address key=static_cast<Address>(read<uint32_t>(keys+16+i*4))<<session.oop_shift;
        if(!key)continue;
        Address value=static_cast<Address>(read<uint32_t>(values+16+i*4))<<session.oop_shift;
        if(!value)continue;
        if(candidate.item.empty()&&key_is(key,"element_name",12)) {
            if(klass(value)!=session.nbt_string)continue;
            Address text=oop(value+0xC);
            if(text)candidate.item=java_string(text);
        } else if(candidate.ammo<0&&key_is(key,"ammo",4)) {
            if(klass(value)!=session.nbt_int)continue;
            int ammo=read<int>(value+0xC);
            if(ammo>=0&&ammo<10000)candidate.ammo=ammo;
        }
    }
    if(oop(object+field(Role::Player,0x2E8))!=stack||oop(stack+field(Role::ItemStack,0x34))!=compound||oop(compound+0xC)!=map||oop(map+0x28)!=keys||oop(map+0x2C)!=values||read<unsigned>(map+0x18)!=revision)return;
    entity.item=std::move(candidate.item);entity.ammo=candidate.ammo;
}


void refresh_camera(Frame& frame) {
    if(!session.pid)return;
    frame.camera_valid=false;frame.camera_view_buffer=0;
    try {
        Address mc=oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78));require_type(mc,session.minecraft);
        if(oop(mc+field(Role::Minecraft,0xC8))!=frame.world)throw std::runtime_error("world changed");
        Address renderer=oop(mc+field(Role::Minecraft,0x160));require_type(renderer,session.renderer);
        Address camera=mirror(session.camera);
        auto matrix=[&](unsigned offset,std::array<double,16>& target) {
            Address buffer=oop(camera+offset);require_type(buffer,session.direct_float);
            if(read<uint32_t>(buffer+0x20)!=16)throw std::runtime_error("invalid matrix capacity");
            if(offset==field(Role::CameraStatic,0x7C))frame.camera_view_buffer=read<Address>(buffer+0x10);
            std::array<float,16> values{};
            if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+0x10)),sizeof(values)))throw std::runtime_error("unreadable camera matrix");
            for(unsigned i=0;i<16;++i){if(!std::isfinite(values[i]))throw std::runtime_error("nonfinite matrix");target[i]=values[i];}
        };
        matrix(field(Role::CameraStatic,0x7C),frame.camera_matrix);matrix(field(Role::CameraStatic,0x74),frame.projection_matrix);
        Address viewport=oop(camera+field(Role::CameraStatic,0x70));require_type(viewport,session.direct_int);
        if(!safe_copy(frame.viewport.data(),reinterpret_cast<void*>(read<Address>(viewport+0x10)),sizeof(int)*4))throw std::runtime_error("unreadable viewport");
        if(frame.viewport[2]<1||frame.viewport[3]<1||frame.viewport[2]>32768||frame.viewport[3]>32768)throw std::runtime_error("invalid viewport");
        if(std::abs(frame.camera_matrix[15]-1)>.01||std::abs(frame.projection_matrix[11]+1)>.01||std::abs(frame.projection_matrix[15])>.01)throw std::runtime_error("invalid perspective");
        frame.origins[0]={read<double>(renderer+field(Role::Renderer,0x28)),read<double>(renderer+field(Role::Renderer,0x20)),read<double>(renderer+field(Role::Renderer,0x10))};
        frame.origins[1]={read<double>(renderer+field(Role::Renderer,0x30)),read<double>(renderer+field(Role::Renderer,0x38)),read<double>(renderer+field(Role::Renderer,0x18))};
        for(const auto& origin:frame.origins)if(!std::isfinite(origin.x)||!std::isfinite(origin.y)||!std::isfinite(origin.z))throw std::runtime_error("invalid origin");
        frame.camera_valid=true;
    }catch(...){frame.camera_valid=false;}
}

std::shared_ptr<const Frame> sample() {
    Address mc = oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78)); require_type(mc, session.minecraft);
    Address world = oop(mc+field(Role::Minecraft,0xC8)), local = oop(mc+field(Role::Minecraft,0x7C)), renderer = oop(mc+field(Role::Minecraft,0x160));
    if (!world || !local || !is_entity(local) || oop(local+field(Role::Entity,0x134)) != world) throw std::runtime_error("waiting for world");
    require_type(renderer, session.renderer);
    auto result = std::make_shared<Frame>();
    result->sample_tick=GetTickCount64();
    try{Address screen=oop(mc+field(Role::Minecraft,0x98));result->screen_open=screen!=0;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.chat){result->hud.chat_open=true;break;}type=read<Address>(type+0x50);}}Address app=oop(mc+field(Role::Minecraft,0x84));require_type(app,session.app);Address settings=oop(app+field(Role::App,108));require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address general=oop(data+16);require_type(general,session.general_settings);auto option=[&](unsigned offset,Address node_type,Address value_type){Address node=oop(general+offset);require_type(node,node_type);Address value=oop(node+(read<unsigned char>(node+13)?24:28));require_type(value,value_type);return value;};result->mouse_sensitivity=read<float>(option(16,session.float_node,session.boxed_float)+12);result->base_fov=read<float>(option(60,session.float_node,session.boxed_float)+12);result->invert_mouse=read<unsigned char>(option(20,session.boolean_node,session.boxed_boolean)+12)!=0;result->input_valid=std::isfinite(result->mouse_sensitivity)&&result->mouse_sensitivity>=0&&result->mouse_sensitivity<=1&&result->base_fov>=30&&result->base_fov<=170;}catch(...){}
    result->world=world;refresh_camera(*result);
    try{result->hud.user=player_name(local);}catch(...){}
    try{Address state=oop(mirror(session.metabolism_holder)+field(Role::MetabolismHolderStatic,0x74));require_type(state,session.metabolism_state);Address data=oop(state+field(Role::MetabolismState,0x3C));require_type(data,session.metabolism);auto& s=result->hud.status;s.health=read<int>(data+0xC);s.max_health=read<int>(data+0x10);s.hydration=read<int>(data+0x18);s.calories=read<int>(data+0x1C);s.comfort=read<int>(data+0x20);s.temperature=read<int>(data+0x24);s.humidity=read<int>(data+0x28);s.radiation=read<int>(data+0x2C);s.bleeding=read<int>(data+0x30);s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health&&s.comfort>=0&&s.comfort<=100&&s.humidity>=0&&s.humidity<=100&&s.radiation>=0&&s.radiation<100000&&s.bleeding>=0&&s.bleeding<100000;}catch(...){}

    result->origins[0] = { read<double>(renderer+field(Role::Renderer,0x28)), read<double>(renderer+field(Role::Renderer,0x20)), read<double>(renderer+field(Role::Renderer,0x10)) };
    result->origins[1] = { read<double>(renderer+field(Role::Renderer,0x30)), read<double>(renderer+field(Role::Renderer,0x38)), read<double>(renderer+field(Role::Renderer,0x18)) };
    try {Address profile=oop(mirror(session.fire_holder)+field(Role::FireHolderStatic,0x74));require_type(profile,session.fire_profile);auto& b=result->ballistics;b.speed_per_tick=read<float>(profile+88);b.gravity_per_tick=read<float>(profile+92);b.friction=read<float>(profile+96);b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1;if(oop(mirror(session.fire_holder)+field(Role::FireHolderStatic,0x74))!=profile)b.valid=false;}catch(...){}
    try {Address info=oop(local+field(Role::PlayerNetwork,0x2F8));require_type(info,session.network_info);Address profile=oop(info+field(Role::Network,0x3C));require_type(profile,session.profile_class);Address local_profile=oop(local+field(Role::Player,0x2C8));require_type(local_profile,session.profile_class);Address id=oop(profile + 0x10),local_id=oop(local_profile + 0x10);if(id!=local_id&&(read<uint64_t>(id+16)!=read<uint64_t>(local_id+16)||read<uint64_t>(id+24)!=read<uint64_t>(local_id+24)))throw std::runtime_error("network profile differs");int ping=read<int>(info+field(Role::Network,0xC));result->ballistics.ping_ms=ping;result->ballistics.ping_valid=ping>0&&ping<=5000;}catch(...){}
    if(!result->ballistics.ping_valid){auto ping=latency::current();if(ping.valid){result->ballistics.ping_valid=true;result->ballistics.ping_ms=ping.milliseconds;result->ballistics.measured_ping=true;}}
    auto players = read_list(oop(world+field(Role::World,0x6C))); result->total = static_cast<unsigned>(players.size());
    for (Address object : players) {
        if (!object || object == local) continue;
        try {
            if (!is_entity(object) || oop(object+field(Role::Entity,0x134)) != world) throw std::runtime_error("wrong entity world");
            Address box = oop(object+field(Role::Entity,0x144)); require_type(box, session.bounds);
            std::array<double, 6> b{};
            if (!safe_copy(b.data(), reinterpret_cast<void*>(box + 16), sizeof(b))) throw std::runtime_error("unreadable AABB");
            auto coordinate=[&](unsigned offset){return b[(field(Role::Bounds,offset)-16)/8];};
            Entity entity{object,{coordinate(24),coordinate(16),coordinate(32)},{coordinate(40),coordinate(48),coordinate(56)}};
            for (double n : b) if (!std::isfinite(n)) throw std::runtime_error("nonfinite AABB");
            if (entity.min.x > entity.max.x || entity.min.y > entity.max.y || entity.min.z > entity.max.z || entity.max.x - entity.min.x > 100 || entity.max.y - entity.min.y > 100 || entity.max.z - entity.min.z > 100) throw std::runtime_error("invalid AABB");
            if (oop(object+field(Role::Entity,0x144)) != box) throw std::runtime_error("AABB changed during read");
            try {entity.name=player_name(object);}catch(...){}
            try {read_held_item(object,entity);}catch(...){entity.item.clear();entity.ammo=-1;}
            result->entities.push_back(entity);
        } catch (...) { result->failed++; }
    }
    if (oop(mc+field(Role::Minecraft,0xC8)) != world || oop(mc+field(Role::Minecraft,0x7C)) != local) throw std::runtime_error("world changed during read");
    return result;
}

namespace {std::atomic<bool> bindings_valid{false},override_active{false};}
bool movement_bindings_valid(){return bindings_valid.load();}bool movement_override_active(){return override_active.load();}
void update_screen_walk(bool menu,bool text,bool capture,bool focused){
 if(!session.pid)return;
 try{Address mc=oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78));require_type(mc,session.minecraft);Address local=oop(mc+field(Role::Minecraft,0x7C)),world=oop(mc+field(Role::Minecraft,0xC8));bool in_world=world&&local&&is_entity(local)&&oop(local+field(Role::Entity,0x134))==world;Address app=oop(mc+field(Role::Minecraft,0x84));require_type(app,session.app);Address settings=oop(app+field(Role::App,108));require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
 std::array<Address,7> objects{};std::array<int,7> keys{};for(unsigned i=0;i<7;++i){Address node=oop(category+12+i*4);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)throw std::runtime_error("invalid option state");Address value=oop(node+(temp?24:28));require_type(value,session.key_binding);if(read<unsigned char>(value+field(Role::Key,24))>1)throw std::runtime_error("invalid key state");objects[i]=value;keys[i]=client_gui::screen_walk::virtual_key(read<int>(value+field(Role::Key,12)));}bindings_valid.store(true);client_gui::screen_walk::set_keys(keys);
 Address screen=oop(mc+field(Role::Minecraft,0x98));bool container=false;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.gui_container){container=true;break;}type=read<Address>(type+0x50);}}
 // Native screens are allowed only for GuiContainer; client-menu input is isolated by our window procedure.
 bool flight=client_gui::freecam::active.load()&&in_world;bool allow=!flight&&client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu&&in_world,container&&in_world,focused,text,capture});bool previous=override_active.load();if(!allow&&!previous&&!flight)return;override_active.store(true);bool handoff=!flight&&in_world&&focused&&!screen&&!menu&&!text&&!capture;
 for(unsigned i=0;i<7;++i){unsigned char pressed=(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0;require_type(objects[i],session.key_binding);if(!safe_copy(reinterpret_cast<void*>(objects[i]+field(Role::Key,24)),&pressed,1))throw std::runtime_error("cannot update movement key");}override_active.store(allow||flight);
 }catch(...){bindings_valid.store(false);}
}

namespace {struct RecoilPatch {Address address{};std::array<float,6> original{};};std::unordered_map<std::string,RecoilPatch> recoil_patches;constexpr unsigned recoil_offsets[]{60,64,68,72,80,84};
std::string profile_identity(Address object){require_type(object,session.fire_profile);return java_string(oop(object+136))+":"+std::to_string(read<uint64_t>(object+16));}
bool restore_patch(const std::string& identity,const RecoilPatch& patch){try{if(profile_identity(patch.address)!=identity)return false;for(unsigned i=0;i<6;++i){float now=read<float>(patch.address+recoil_offsets[i]);if(now==0&&!safe_copy(reinterpret_cast<void*>(patch.address+recoil_offsets[i]),&patch.original[i],4))return false;}return true;}catch(...){return false;}}
}
namespace {
Address timer_object{};
float timer_original{},timer_written{};
void update_timer(bool restore) {
    client_gui::timer::active.store(false);
    auto reset=[] {
        if(timer_object) {
            try {
                require_type(timer_object,session.timer);
                if(read<float>(timer_object+0x1C)==timer_written)
                    safe_copy(reinterpret_cast<void*>(timer_object+0x1C),&timer_original,4);
            } catch(...) { }
        }
        timer_object=0;
    };
    if(restore||!client_gui::timer::enabled) {reset();return;}
    try {
        Address mc=oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78));require_type(mc,session.minecraft);
        Address local=oop(mc+field(Role::Minecraft,0x7C)),world=oop(mc+field(Role::Minecraft,0xC8));
        if(!local||!world||!is_entity(local)||oop(local+field(Role::Entity,0x134))!=world) {reset();return;}
        Address current=oop(mc+field(Role::Minecraft,0xE4));require_type(current,session.timer);
        if(timer_object!=current) {
            reset();float original=read<float>(current+0x1C);
            if(!std::isfinite(original)||original<40||original>60)return;
            timer_object=current;timer_original=original;timer_written=original;
        }
        float now=read<float>(current+0x1C);
        if(now!=timer_written) {reset();return;}
        float value=client_gui::timer::interval(timer_original,client_gui::timer::multiplier);
        if(!safe_copy(reinterpret_cast<void*>(current+0x1C),&value,4)) {reset();return;}
        timer_written=value;client_gui::timer::active.store(true);
    } catch(...) {reset();}
}
}
namespace {
Address sprint_key{};bool sprint_owned=false;
void update_movement_assist(bool restore) {
 namespace a=client_gui::movement_assist;
 a::sprinting.store(false);
 auto release_sprint=[] {
  if(sprint_owned&&sprint_key){try{require_type(sprint_key,session.key_binding);int key=client_gui::screen_walk::virtual_key(read<int>(sprint_key+field(Role::Key,12)));if(!(GetAsyncKeyState(key)&0x8000)){unsigned char up=0;safe_copy(reinterpret_cast<void*>(sprint_key+field(Role::Key,24)),&up,1);}}catch(...){}}
  sprint_owned=false;sprint_key=0;
 };
 try {
  if(restore||!a::auto_sprint){release_sprint();return;}
  Address mc=oop(mirror(session.minecraft)+field(Role::MinecraftStatic,0x78));require_type(mc,session.minecraft);
  Address local=oop(mc+field(Role::Minecraft,0x7C)),world=oop(mc+field(Role::Minecraft,0xC8));
  bool allowed=GetForegroundWindow()==client_gui::detail::game_window&&!client_gui::detail::menu_open.load()&&!oop(mc+field(Role::Minecraft,0x98))&&!client_gui::freecam::active.load();
  if(!allowed||!local||!world||!is_entity(local)||oop(local+field(Role::Entity,0x134))!=world){release_sprint();return;}
  Address app=oop(mc+field(Role::Minecraft,0x84));require_type(app,session.app);Address settings=oop(app+field(Role::App,0x6C));require_type(settings,session.settings);
  Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
  auto key_object=[&](unsigned offset){Address node=oop(category+offset);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)throw std::runtime_error("invalid movement option");Address value=oop(node+(temp?24:28));require_type(value,session.key_binding);return value;};
  auto down=[&](unsigned offset){Address value=key_object(offset);int key=client_gui::screen_walk::virtual_key(read<int>(value+field(Role::Key,12)));return key&&(GetAsyncKeyState(key)&0x8000);};
  bool forward=down(12)&&!down(20),sneaking=down(32);
  if(a::auto_sprint&&forward&&!sneaking){Address value=key_object(36);if(sprint_key&&sprint_key!=value)release_sprint();sprint_key=value;unsigned char pressed=1;if(safe_copy(reinterpret_cast<void*>(value+field(Role::Key,24)),&pressed,1)){sprint_owned=true;a::sprinting.store(true);}}
  else release_sprint();

 }catch(...){release_sprint();}
}
}
void update_game_effects(bool restore){if(!session.pid)return;update_timer(restore);update_movement_assist(restore);client_gui::detail::recoil_ready.store(false);bool enabled=client_gui::detail::no_recoil_on&&!restore;
 if(!enabled){for(auto& pair:recoil_patches)restore_patch(pair.first,pair.second);}
 try{Address current=oop(mirror(session.fire_holder)+field(Role::FireHolderStatic,0x74));std::string key=profile_identity(current);auto found=recoil_patches.find(key);if(!enabled){if(found!=recoil_patches.end()){auto patch=found->second;patch.address=current;restore_patch(key,patch);}if(restore)recoil_patches.clear();return;}
 std::array<float,6> values{};for(unsigned i=0;i<6;++i){values[i]=read<float>(current+recoil_offsets[i]);if(!std::isfinite(values[i])||std::abs(values[i])>1000)return;}if(found==recoil_patches.end()){if(recoil_patches.size()>256)return;recoil_patches.emplace(key,RecoilPatch{current,values});}else found->second.address=current;
 float zero=0;for(auto offset:recoil_offsets)if(!safe_copy(reinterpret_cast<void*>(current+offset),&zero,4))return;client_gui::detail::recoil_ready.store(true);
 }catch(...){}
 if(restore)recoil_patches.clear();
}

}
