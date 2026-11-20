#include "client/modules/movement/freecam.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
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

std::string player_name(Address object){Address profile=oop(object + 0x2C8);require_type(profile,session.profile_class);return java_string(oop(profile+0x14));}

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
    Address stack=oop(object+0x2E8);
    if(!stack)return;
    require_type(stack,session.item_stack);
    Address compound=oop(stack+0x34);
    if(!compound)return;
    require_type(compound,session.nbt_compound);
    Address map=oop(compound+0xC);
    require_type(map,session.nbt_map);
    Address keys=oop(map+0x28),values=oop(map+0x2C);
    if(!keys||!values)return;
    unsigned length=read<uint32_t>(keys+12);
    if(length!=read<uint32_t>(values+12)||length>4096)return;
    for(unsigned i=0;i<length&&(entity.item.empty()||entity.ammo<0);++i) {
        Address key=static_cast<Address>(read<uint32_t>(keys+16+i*4))<<session.oop_shift;
        if(!key)continue;
        Address value=static_cast<Address>(read<uint32_t>(values+16+i*4))<<session.oop_shift;
        if(!value)continue;
        if(entity.item.empty()&&key_is(key,"element_name",12)) {
            if(klass(value)!=session.nbt_string)continue;
            Address text=oop(value+0xC);
            if(text)entity.item=java_string(text);
        } else if(entity.ammo<0&&key_is(key,"ammo",4)) {
            if(klass(value)!=session.nbt_int)continue;
            int ammo=read<int>(value+0xC);
            if(ammo>=0&&ammo<10000)entity.ammo=ammo;
        }
    }
}


void refresh_camera(Frame& frame) {
    if(!session.pid)return;
    frame.camera_valid=false;frame.camera_view_buffer=0;
    try {
        Address mc=oop(mirror(session.minecraft) + 0x78);require_type(mc,session.minecraft);
        if(oop(mc + 0xC8)!=frame.world)throw std::runtime_error("world changed");
        Address renderer=oop(mc + 0x160);require_type(renderer,session.renderer);
        Address camera=mirror(session.camera);
        auto matrix=[&](unsigned offset,std::array<double,16>& target) {
            Address buffer=oop(camera+offset);require_type(buffer,session.direct_float);
            if(read<uint32_t>(buffer+0x20)!=16)throw std::runtime_error("invalid matrix capacity");
            if(offset==0x7C)frame.camera_view_buffer=read<Address>(buffer+0x10);
            std::array<float,16> values{};
            if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+0x10)),sizeof(values)))throw std::runtime_error("unreadable camera matrix");
            for(unsigned i=0;i<16;++i){if(!std::isfinite(values[i]))throw std::runtime_error("nonfinite matrix");target[i]=values[i];}
        };
        matrix(0x7C,frame.camera_matrix);matrix(0x74,frame.projection_matrix);
        Address viewport=oop(camera + 0x70);require_type(viewport,session.direct_int);
        if(!safe_copy(frame.viewport.data(),reinterpret_cast<void*>(read<Address>(viewport+0x10)),sizeof(int)*4))throw std::runtime_error("unreadable viewport");
        if(frame.viewport[2]<1||frame.viewport[3]<1||frame.viewport[2]>32768||frame.viewport[3]>32768)throw std::runtime_error("invalid viewport");
        if(std::abs(frame.camera_matrix[15]-1)>.01||std::abs(frame.projection_matrix[11]+1)>.01||std::abs(frame.projection_matrix[15])>.01)throw std::runtime_error("invalid perspective");
        frame.origins[0]={read<double>(renderer + 0x28),read<double>(renderer + 0x20),read<double>(renderer + 0x10)};
        frame.origins[1]={read<double>(renderer + 0x30),read<double>(renderer + 0x38),read<double>(renderer + 0x18)};
        for(const auto& origin:frame.origins)if(!std::isfinite(origin.x)||!std::isfinite(origin.y)||!std::isfinite(origin.z))throw std::runtime_error("invalid origin");
        frame.camera_valid=true;
    }catch(...){frame.camera_valid=false;}
}

std::shared_ptr<const Frame> sample() {
    Address mc = oop(mirror(session.minecraft) + 0x78); require_type(mc, session.minecraft);
    Address world = oop(mc + 0xC8), local = oop(mc + 0x7C), renderer = oop(mc + 0x160);
    if (!world || !local || !is_entity(local) || oop(local + 0x134) != world) throw std::runtime_error("waiting for world");
    require_type(renderer, session.renderer);
    auto result = std::make_shared<Frame>();
    result->sample_tick=GetTickCount64();
    try{Address screen=oop(mc + 0x98);result->screen_open=screen!=0;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.chat){result->hud.chat_open=true;break;}type=read<Address>(type+0x50);}}Address app=oop(mc + 0x84);require_type(app,session.app);Address settings=oop(app + 108);require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address general=oop(data+16);require_type(general,session.general_settings);auto option=[&](unsigned offset,Address node_type,Address value_type){Address node=oop(general+offset);require_type(node,node_type);Address value=oop(node+(read<unsigned char>(node+13)?24:28));require_type(value,value_type);return value;};result->mouse_sensitivity=read<float>(option(16,session.float_node,session.boxed_float)+12);result->base_fov=read<float>(option(60,session.float_node,session.boxed_float)+12);result->invert_mouse=read<unsigned char>(option(20,session.boolean_node,session.boxed_boolean)+12)!=0;result->input_valid=std::isfinite(result->mouse_sensitivity)&&result->mouse_sensitivity>=0&&result->mouse_sensitivity<=1&&result->base_fov>=30&&result->base_fov<=170;}catch(...){}
    result->world=world;refresh_camera(*result);
    try{result->hud.user=player_name(local);}catch(...){}
    try{Address state=oop(mirror(session.metabolism_holder) + 0x74);require_type(state,session.metabolism_state);Address data=oop(state + 0x3C);require_type(data,session.metabolism);auto& s=result->hud.status;s.health=read<int>(data+0xC);s.max_health=read<int>(data+0x10);s.hydration=read<int>(data+0x18);s.calories=read<int>(data+0x1C);s.comfort=read<int>(data+0x20);s.temperature=read<int>(data+0x24);s.humidity=read<int>(data+0x28);s.radiation=read<int>(data+0x2C);s.bleeding=read<int>(data+0x30);s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health&&s.comfort>=0&&s.comfort<=100&&s.humidity>=0&&s.humidity<=100&&s.radiation>=0&&s.radiation<100000&&s.bleeding>=0&&s.bleeding<100000;}catch(...){}

    result->origins[0] = { read<double>(renderer + 0x28), read<double>(renderer + 0x20), read<double>(renderer + 0x10) };
    result->origins[1] = { read<double>(renderer + 0x30), read<double>(renderer + 0x38), read<double>(renderer + 0x18) };
    try {Address profile=oop(mirror(session.fire_holder) + 0x74);require_type(profile,session.fire_profile);auto& b=result->ballistics;b.speed_per_tick=read<float>(profile+88);b.gravity_per_tick=read<float>(profile+92);b.friction=read<float>(profile+96);b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1;if(oop(mirror(session.fire_holder) + 0x74)!=profile)b.valid=false;}catch(...){}
    try {Address info=oop(local + 0x2F8);require_type(info,session.network_info);Address profile=oop(info + 0x3C);require_type(profile,session.profile_class);Address local_profile=oop(local + 0x2C8);require_type(local_profile,session.profile_class);Address id=oop(profile + 0x10),local_id=oop(local_profile + 0x10);if(id!=local_id&&(read<uint64_t>(id+16)!=read<uint64_t>(local_id+16)||read<uint64_t>(id+24)!=read<uint64_t>(local_id+24)))throw std::runtime_error("network profile differs");int ping=read<int>(info+0xC);result->ballistics.ping_ms=ping;result->ballistics.ping_valid=ping>0&&ping<=5000;}catch(...){}
    if(!result->ballistics.ping_valid){auto ping=latency::current();if(ping.valid){result->ballistics.ping_valid=true;result->ballistics.ping_ms=ping.milliseconds;result->ballistics.measured_ping=true;}}
    auto players = read_list(oop(world + 0x6C)); result->total = static_cast<unsigned>(players.size());
    for (Address object : players) {
        if (!object || object == local) continue;
        try {
            if (!is_entity(object) || oop(object + 0x134) != world) throw std::runtime_error("wrong entity world");
            Address box = oop(object + 0x144); require_type(box, session.bounds);
            std::array<double, 6> b{};
            if (!safe_copy(b.data(), reinterpret_cast<void*>(box + 16), sizeof(b))) throw std::runtime_error("unreadable AABB");
            Entity entity{ object, { b[1], b[0], b[2] }, { b[3], b[4], b[5] } };
            for (double n : b) if (!std::isfinite(n)) throw std::runtime_error("nonfinite AABB");
            if (entity.min.x > entity.max.x || entity.min.y > entity.max.y || entity.min.z > entity.max.z || entity.max.x - entity.min.x > 100 || entity.max.y - entity.min.y > 100 || entity.max.z - entity.min.z > 100) throw std::runtime_error("invalid AABB");
            if (oop(object + 0x144) != box) throw std::runtime_error("AABB changed during read");
            try {entity.name=player_name(object);}catch(...){}
            try {read_held_item(object,entity);}catch(...){entity.item.clear();entity.ammo=-1;}
            result->entities.push_back(entity);
        } catch (...) { result->failed++; }
    }
    if (oop(mc + 0xC8) != world || oop(mc + 0x7C) != local) throw std::runtime_error("world changed during read");
    return result;
}

namespace {std::atomic<bool> bindings_valid{false},override_active{false};}
bool movement_bindings_valid(){return bindings_valid.load();}bool movement_override_active(){return override_active.load();}
void update_screen_walk(bool menu,bool text,bool capture,bool focused){
 if(!session.pid)return;
 try{Address mc=oop(mirror(session.minecraft) + 0x78);require_type(mc,session.minecraft);Address local=oop(mc + 0x7C),world=oop(mc + 0xC8);bool in_world=world&&local&&is_entity(local)&&oop(local + 0x134)==world;Address app=oop(mc + 0x84);require_type(app,session.app);Address settings=oop(app + 108);require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
 std::array<Address,7> objects{};std::array<int,7> keys{};for(unsigned i=0;i<7;++i){Address node=oop(category+12+i*4);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)throw std::runtime_error("invalid option state");Address value=oop(node+(temp?24:28));require_type(value,session.key_binding);if(read<unsigned char>(value+24)>1)throw std::runtime_error("invalid key state");objects[i]=value;keys[i]=client_gui::screen_walk::virtual_key(read<int>(value+12));}bindings_valid.store(true);client_gui::screen_walk::set_keys(keys);
 Address screen=oop(mc + 0x98);bool container=false;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.gui_container){container=true;break;}type=read<Address>(type+0x50);}}
 // Native screens are allowed only for GuiContainer; client-menu input is isolated by our window procedure.
 bool flight=client_gui::freecam::active.load()&&in_world;bool allow=!flight&&client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu&&in_world,container&&in_world,focused,text,capture});bool previous=override_active.load();if(!allow&&!previous&&!flight)return;override_active.store(true);bool handoff=!flight&&in_world&&focused&&!screen&&!menu&&!text&&!capture;
 for(unsigned i=0;i<7;++i){unsigned char pressed=(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0;require_type(objects[i],session.key_binding);if(!safe_copy(reinterpret_cast<void*>(objects[i]+24),&pressed,1))throw std::runtime_error("cannot update movement key");}override_active.store(allow||flight);
 }catch(...){bindings_valid.store(false);}
}

namespace {struct RecoilPatch {Address address{};std::array<float,6> original{};};std::unordered_map<std::string,RecoilPatch> recoil_patches;constexpr unsigned recoil_offsets[]{60,64,68,72,80,84};
std::string profile_identity(Address object){require_type(object,session.fire_profile);return java_string(oop(object+136))+":"+std::to_string(read<uint64_t>(object+16));}
bool restore_patch(const std::string& identity,const RecoilPatch& patch){try{if(profile_identity(patch.address)!=identity)return false;for(unsigned i=0;i<6;++i){float now=read<float>(patch.address+recoil_offsets[i]);if(now==0&&!safe_copy(reinterpret_cast<void*>(patch.address+recoil_offsets[i]),&patch.original[i],4))return false;}return true;}catch(...){return false;}}
}
void update_game_effects(bool restore){if(!session.pid)return;client_gui::detail::recoil_ready.store(false);bool enabled=client_gui::detail::no_recoil_on&&!restore;
 if(!enabled){for(auto& pair:recoil_patches)restore_patch(pair.first,pair.second);}
 try{Address current=oop(mirror(session.fire_holder) + 0x74);std::string key=profile_identity(current);auto found=recoil_patches.find(key);if(!enabled){if(found!=recoil_patches.end()){auto patch=found->second;patch.address=current;restore_patch(key,patch);}if(restore)recoil_patches.clear();return;}
 std::array<float,6> values{};for(unsigned i=0;i<6;++i){values[i]=read<float>(current+recoil_offsets[i]);if(!std::isfinite(values[i])||std::abs(values[i])>1000)return;}if(found==recoil_patches.end()){if(recoil_patches.size()>256)return;recoil_patches.emplace(key,RecoilPatch{current,values});}else found->second.address=current;
 float zero=0;for(auto offset:recoil_offsets)if(!safe_copy(reinterpret_cast<void*>(current+offset),&zero,4))return;client_gui::detail::recoil_ready.store(true);
 }catch(...){}
 if(restore)recoil_patches.clear();
}

}
