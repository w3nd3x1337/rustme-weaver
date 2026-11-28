#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/recoil_curve.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/visuals/perspective.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/modules/combat/silent_state.hpp"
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
#include "client/game/generated/autodump.generated.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/game/latency.hpp"
#include "client/game/encoded_numbers.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/movement/nofall.hpp"
#include "client/modules/movement/freecam.hpp"
#include "client/ui/Menu/guiState.hpp"

namespace internal_client {
#ifdef WEAVER_LIVE_READ_TEST
namespace {HANDLE read_only_process{};DWORD read_only_pid{};}
#endif
bool safe_copy(void* destination, const void* source, size_t size) noexcept {
#ifdef WEAVER_LIVE_READ_TEST
    if(read_only_process){SIZE_T count{};return ReadProcessMemory(read_only_process,source,destination,size,&count)&&count==size;}
#endif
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
    Address object = read<Address>(read<Address>(type + session.mirror_offset));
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

#include "client/game/layout22.inc"
#include "client/game/auto_native.inc"
#include "client/game/loot_native.inc"

void load_session() {
    std::ifstream file(directory / L"session.json", std::ios::binary);
    std::string json((std::istreambuf_iterator<char>(file)), {});
    if (!file || json.empty()) throw std::runtime_error("session.json missing");
    auto number = [&](const char* key) { return std::stoull(property(json, key), nullptr, 0); };
    session.pid = static_cast<DWORD>(number("processId"));
    DWORD expected_pid=GetCurrentProcessId();
#ifdef WEAVER_LIVE_READ_TEST
    if(read_only_process)expected_pid=read_only_pid;
#endif
    if (session.pid != expected_pid) throw std::runtime_error("session belongs to another process");
    session.loot_widget=number("lootWidgetKlass");session.loot_slot=number("lootSlotKlass");session.widget_base=number("widgetBaseKlass");session.container_model=number("containerModelKlass");session.player_inventory=number("playerInventoryKlass");
    session.hit_marker=number("hitMarkerKlass");session.hit_marker_kind=number("hitMarkerKindKlass");session.hit_marker_object=number("hitMarkerObject");
    session.timer = number("timerKlass"); session.minecraft = number("minecraftKlass"); session.klass_base = number("klassBase");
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
    HANDLE identity_process=GetCurrentProcess();
#ifdef WEAVER_LIVE_READ_TEST
    if(read_only_process)identity_process=read_only_process;
#endif
    if (!GetProcessTimes(identity_process, &creation, &exit, &kernel, &user)) throw std::runtime_error("cannot validate process creation time");
    ULARGE_INTEGER time{}; time.LowPart = creation.dwLowDateTime; time.HighPart = creation.dwHighDateTime;
    if (time.QuadPart + 504911232000000000ULL != std::stoull(property(json, "processStartUtcTicks"))) throw std::runtime_error("session belongs to an earlier process instance");
    std::string layout_version;try{layout_version=property(json,"layoutVersion");}catch(...){}
    bool boxed_layout=layout_version=="20261124"||layout_version=="20261124r2"||layout_version=="auto-native-v1";
    session.mirror_offset=boxed_layout?0xF8:0x70;session.super_offset=boxed_layout?0xA0:0x50;
    session.pool_offset=boxed_layout?0x128:0x168;session.name_index_offset=boxed_layout?0x1C8:0x19A;
    auto metadata_offset=[&](const char* name,unsigned fallback){if(json.find('"'+std::string(name)+'"')==std::string::npos)return fallback;auto found=number(name);if(!found)return fallback;if(found<8||found>0x1000)throw std::runtime_error("invalid JVM metadata offset");return static_cast<unsigned>(found);};
    session.mirror_offset=metadata_offset("jvmMirrorOffset",session.mirror_offset);
    session.super_offset=metadata_offset("jvmSuperOffset",session.super_offset);
    session.pool_offset=metadata_offset("jvmPoolOffset",session.pool_offset);
    session.name_index_offset=metadata_offset("jvmNameIndexOffset",session.name_index_offset);
    if(boxed_layout){session.boxed_integer=number("boxedIntegerKlass");session.boxed_long=number("boxedLongKlass");}
    layout22::load(json);
    auto_native::load(json);
    loot_native::load();
    if(layout22::active)log_line("Live layout "+layout_version+(boxed_layout?": boxed coordinates, players and camera; module migration in progress":": dynamic fields and rotated AABB"));
}

bool is_entity(Address object) {
    Address current = klass(object);
    for (unsigned depth = 0; current && depth < 32; ++depth) {
        if (current == session.entity_base) return true;
        current = read<Address>(current + session.super_offset);
    }
    return false;
}

#ifdef WEAVER_LIVE_READ_TEST
std::shared_ptr<const Frame> read_only_sample(const std::filesystem::path& folder,DWORD pid) {
    if(read_only_process)throw std::runtime_error("read-only sample already active");
    HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid);
    if(!process)throw std::runtime_error("cannot open game for read-only sample");
    read_only_process=process;read_only_pid=pid;directory=folder;
    try{load_session();auto frame=sample();read_only_process=nullptr;read_only_pid=0;CloseHandle(process);return frame;}
    catch(...){read_only_process=nullptr;read_only_pid=0;CloseHandle(process);throw;}
}
#endif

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
    for(unsigned depth=0;type&&depth<32;++depth){if(type==expected)return true;type=read<Address>(type+session.super_offset);}
    return false;
}
}
bool loot_bindings_ready(){return auto_native::active?loot_native::layout.ready:session.loot_widget&&session.loot_slot;}
client_gui::fastloot::Context loot_context() {
    client_gui::fastloot::Context result;
    if(auto_native::active)return loot_native::context();
    if(!session.pid||layout22::active)return result;
    try {
        Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
        Address screen=oop(mc+0x98);
        if(!inherits(screen,session.gui_container))return result;
        Address local=oop(mc+0xD0);if(!is_entity(local))return result;
        Address own=oop(local+0x2EC);require_type(own,session.player_inventory);
        Address model=oop(screen+0xC0);if(!inherits(model,session.container_model))return result;
        auto slots=read_list(oop(model+0x2C));
        std::unordered_set<Address> source;
        for(Address slot:slots)if(inherits(slot,session.loot_slot)&&oop(slot+0x1C)!=own)source.insert(slot);
        if(source.empty())return result;
        RECT client{};if(!GetClientRect(client_gui::detail::game_window,&client)||client.right<=0||client.bottom<=0)return result;
        auto nodes=read_list(oop(screen+0x80));std::unordered_set<Address> seen;
        for(size_t i=0;i<nodes.size()&&i<2048;++i) {
            Address widget=nodes[i];if(!widget||!seen.insert(widget).second||!inherits(widget,session.widget_base))continue;
            try {
                auto children=read_list(oop(widget+0x8C));
                if(nodes.size()+children.size()<=2048)nodes.insert(nodes.end(),children.begin(),children.end());
            }catch(...){}
            if(klass(widget)!=session.loot_widget)continue;
            Address callback=oop(widget+0xA8);if(!callback||oop(callback+0x10)!=screen)continue;
            Address slot=oop(callback+0xC);if(!source.count(slot))continue;
            Address stack=oop(widget+0xB0);if(!stack)continue;require_type(stack,session.item_stack);
            if(stack==oop(mirror(session.item_stack)+0x74))continue;
            float scale=read<float>(widget+0xC),x=read<float>(widget+0x24),y=read<float>(widget+0x20);
            if(!std::isfinite(scale)||scale<.5f||scale>8||!std::isfinite(x)||!std::isfinite(y))continue;
            double px=(x+17.5)*scale,py=(y+17.5)*scale;
            if(px<0||py<0||px>=client.right||py>=client.bottom)continue;
            result.targets.push_back({slot,static_cast<int>(std::lround(px)),static_cast<int>(std::lround(py)),stack});
        }
        if(oop(mc+0x98)!=screen||oop(screen+0xC0)!=model)return {};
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

// РљР»СЋС‡Рё NBT СЃСЂР°РІРЅРёРІР°РµРј РїРѕР±Р°Р№С‚РѕРІРѕ: РёРјСЏ РїСЂРµРґРјРµС‚Р° С‡РёС‚Р°РµС‚СЃСЏ РєР°Р¶РґС‹Р№ РєР°РґСЂ РґР»СЏ РєР°Р¶РґРѕР№ СЃСѓС‰РЅРѕСЃС‚Рё,
// Рё Р»РёС€РЅРёРµ РІС‹РґРµР»РµРЅРёСЏ РїР°РјСЏС‚Рё С‚СѓС‚ РЅРµ РЅСѓР¶РЅС‹.
bool key_is(Address name,const char* text,unsigned length) {
    if(!name||klass(name)!=session.string_class)return false;
    if(read<unsigned char>(name+0x10))return false;
    Address bytes=oop(name+0x14);
    if(read<uint32_t>(bytes+12)!=length)return false;
    for(unsigned i=0;i<length;++i)if(read<unsigned char>(bytes+16+i)!=static_cast<unsigned char>(text[i]))return false;
    return true;
}

// РџСЂРµРґРјРµС‚ РІ СЂСѓРєРµ: ItemStack Р»РµР¶РёС‚ РІ СЃР°РјРѕР№ СЃСѓС‰РЅРѕСЃС‚Рё, Р° СЂСѓСЃС‚РѕРІС‹Р№ С‚РёРї Рё РїР°С‚СЂРѕРЅС‹ вЂ” РІ РµРіРѕ NBT.
// Р’Р°РЅРёР»СЊРЅРѕРµ РѕРїРёСЃР°РЅРёРµ РїСЂРµРґРјРµС‚Р° РґР»СЏ РІСЃРµС… СЂСѓСЃС‚РѕРІС‹С… РІРµС‰РµР№ РѕРґРЅРѕ Рё С‚Рѕ Р¶Рµ, РїРѕСЌС‚РѕРјСѓ РёРґС‘С‚ С‚РѕР»СЊРєРѕ NBT.
void read_held_item(Address object,Entity& entity) {
    Address stack=oop(object+0x2CC);
    if(!stack)return;
    require_type(stack,session.item_stack);
    Address compound=oop(stack+0x28);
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

std::string stack_identifier(Address stack) {
 require_type(stack,session.item_stack);Address compound=oop(stack+0x28);if(!compound)return {};
 require_type(compound,session.nbt_compound);Address map=oop(compound+12);require_type(map,session.nbt_map);
 Address keys=oop(map+40),values=oop(map+44);if(!keys||!values)return {};
 unsigned count=read<uint32_t>(keys+12);if(count>4096||read<uint32_t>(values+12)!=count)return {};
 for(unsigned i=0;i<count;++i){Address key=oop(keys+16+i*4);if(!key_is(key,"element_name",12))continue;
  Address value=oop(values+16+i*4);require_type(value,session.nbt_string);return java_string(oop(value+12));}
 return {};
}
void sample_world_markers(Address world,Frame& frame) {
 if(!client_gui::world_esp::enabled)return;
 std::unordered_set<Address> players;for(Address p:read_list(oop(world+0x90)))players.insert(p);
 for(Address object:read_list(oop(world+0x8C))){
  if(!object||players.count(object))continue;
  try{
   if(!is_entity(object)||oop(object+0x128)!=world)continue;
   auto add=[&](Address stack){if(!stack||klass(stack)!=session.item_stack)return false;
    std::string id=stack_identifier(stack);auto kind=client_gui::world_esp::classify(id);if(!client_gui::world_esp::visible(kind))return false;
    Address box=oop(object+0x12C);require_type(box,session.bounds);std::array<double,6>b{};
    if(!safe_copy(b.data(),reinterpret_cast<void*>(box+16),sizeof(b)))return false;
    for(double v:b)if(!std::isfinite(v))return false;
    if(b[1]>b[3]||b[0]>b[4]||b[2]>b[5])return false;
    frame.markers.push_back({object,{(b[1]+b[3])/2,b[4],(b[2]+b[5])/2},kind,id});return true;};
   bool found=false;
   for(unsigned offset:{0x248u,0x25Cu}){try{if(add(oop(object+offset))){found=true;break;}}catch(...){}}
   if(found)continue;
   for(unsigned offset:{0x27Cu,0x290u}){
    try{Address wrapper=oop(object+offset);if(!wrapper)continue;Address list=oop(wrapper+16);if(!list)continue;Address array=oop(list+16);if(!array)continue;
     unsigned count=read<uint32_t>(array+12);if(count>16)continue;
     for(unsigned i=0;i<count;++i)if(add(oop(array+16+i*4))){found=true;break;}
    }catch(...){}if(found)break;
   }
  }catch(...){}
 }
}

std::string player_name(Address object){Address profile=oop(object+0x2DC);require_type(profile,session.profile_class);return java_string(oop(profile+0x14));}

std::shared_ptr<const Frame> sample22() {
    using namespace layout22;
    Address mc=minecraft(),current_world=world(mc),local=ref(mc,"double");
    if(!current_world||!local||!is_entity(local)||entity_world(local)!=current_world)throw std::runtime_error("waiting for live world");
    auto frame=std::make_shared<Frame>();frame->world=current_world;frame->sample_tick=GetTickCount64();
    frame->screen_open=screen_open(mc);
    try{Address screen=ref(mc,"boolean");frame->hud.chat_open=instance_of(screen,gui_screen)&&named_type(screen,"rustme/2819689717669");}catch(...){}
    try{
        Address view=updated?ref(ref(local,"bb"),"abstract"):ref(ref(mc,"$rm$refs$f7d2ee46"),"$r$ff0f3f86");
        if(named_type(view,updated?"rustme/4442080169318":"rustme/2302266275")){
            unsigned char state=value<unsigned char>(view,updated?"boolean":"double");
            frame->aiming_valid=state<=1;
            frame->aiming=state==1&&!frame->screen_open&&!held_item(local).empty();
        }
    }catch(...){}
    try{settings(mc,*frame);}catch(...){}
    try{frame->hud.user=name(local);}catch(...){}
    try{auto box=bounds(local);auto& hud=frame->hud;hud.position_x=(box[0]+box[3])*.5;hud.position_z=(box[2]+box[5])*.5;hud.position_world=current_world;hud.position_tick=frame->sample_tick;hud.position_valid=std::isfinite(hud.position_x)&&std::isfinite(hud.position_z);}catch(...){}
    try{
        {
            Address state=ref(ref(ref(mc,"$rm$refs$f7d2ee46"),"$r$9cd81257"),"assert");
            require_type(state,session.metabolism_state);Address data=ref(state,"else");require_type(data,session.metabolism);
            auto& s=frame->hud.status;
            s.health=value<int>(data,"health");s.max_health=value<int>(data,"maxHealth");s.hydration=value<int>(data,"hydration");
            s.calories=value<int>(data,"calories");s.comfort=value<int>(data,"comfort");s.temperature=value<int>(data,"temperature");
            s.humidity=value<int>(data,"humidity");s.radiation=value<int>(data,"radiation");s.bleeding=value<int>(data,"bleeding");
            s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health&&s.comfort>=0&&s.comfort<=100&&s.humidity>=0&&s.humidity<=100;
        }
    }catch(...){}
    try{
        if(session.fire_holder&&!fire_field.empty()){
            Address profile=oop(mirror(session.fire_holder)+offset(session.fire_holder,fire_field.c_str()));require_type(profile,session.fire_profile);
            auto& b=frame->ballistics;b.speed_per_tick=value<float>(profile,"bulletSpeed");b.gravity_per_tick=value<float>(profile,"bulletGravity");b.friction=value<float>(profile,"bulletFriction");
            b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1;
        }
    }catch(...){}
    auto ping=latency::current();if(ping.valid){frame->ballistics.ping_valid=true;frame->ballistics.ping_ms=ping.milliseconds;frame->ballistics.measured_ping=true;}
    auto players=read_list(ref(current_world,"native"));frame->total=static_cast<unsigned>(players.size());
    for(Address player:players){
        if(!player||player==local)continue;
        try{
            if(!is_entity(player)||entity_world(player)!=current_world)throw std::runtime_error("wrong live entity world");
            auto b=bounds(player);Entity entity{player,{b[0],b[1],b[2]},{b[3],b[4],b[5]}};
            try{entity.name=name(player);}catch(...){}
            try{entity.item=held_item(player);}catch(...){}
            frame->entities.push_back(std::move(entity));
        }catch(const std::exception& e){++frame->failed;
#ifdef WEAVER_LIVE_READ_TEST
            if(read_only_process)log_line("live entity "+std::to_string(player)+": "+e.what());
#endif
        }
    }
    try{world_markers(current_world,local,*frame);}catch(...){}
    try{skin_materials(local,*frame);}catch(...){frame->skin_weapon.clear();frame->skin_textures.clear();}
    refresh_camera(*frame);
    if(world(mc)!=current_world||ref(mc,"double")!=local)throw std::runtime_error("live world changed during read");
    return frame;
}

std::shared_ptr<const Frame> sample24() {
    using namespace layout22;
    Address mc=minecraft(),current_world=world(mc),local=ref(mc,plain?"MF":"BJ");
    if(!local||!current_world||!is_entity(local)||entity_world(local)!=current_world)throw std::runtime_error("waiting for boxed world");
    auto frame=std::make_shared<Frame>();frame->world=current_world;frame->sample_tick=GetTickCount64();
    frame->screen_open=screen_open(mc);
    if(plain){
        try{frame->hud.chat_open=named_type(ref(mc,"ZF"),"rustme/6253049618737");}catch(...){}
        try{settings(mc,*frame);}catch(...){}
        try{Address controls=ref(ref(local,"Ux"),"SHd");if(named_type(controls,"ru/rustme/gun/action/input/GunControls")){auto state=value<unsigned char>(controls,"aim");frame->aiming_valid=state<=1;frame->aiming=state==1&&!frame->screen_open&&!held_item(local).empty();}}catch(...){}
        try{
            Address data=ref(ref(ref(ref(ref(ref(mc,"dG"),"default"),"rRe"),"abstract"),"Jud"),"break");require_type(data,session.metabolism);auto& status=frame->hud.status;
            status.health=value<int>(data,"health");status.max_health=value<int>(data,"maxHealth");status.hydration=value<int>(data,"hydration");status.calories=value<int>(data,"calories");status.comfort=value<int>(data,"comfort");status.temperature=value<int>(data,"temperature");status.humidity=value<int>(data,"humidity");status.radiation=value<int>(data,"radiation");status.bleeding=value<int>(data,"bleeding");status.valid=status.max_health>0&&status.max_health<100000&&status.health>=0&&status.health<=status.max_health;
        }catch(...){}
        try{Address profile=oop(mirror(session.fire_holder)+offset(session.fire_holder,fire_field.c_str()));require_type(profile,session.fire_profile);auto& b=frame->ballistics;b.speed_per_tick=value<float>(profile,"bulletSpeed");b.gravity_per_tick=value<float>(profile,"bulletGravity");b.friction=value<float>(profile,"bulletFriction");b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1;}catch(...){}
        auto ping=latency::current();if(ping.valid){frame->hud.ping_ms=ping.milliseconds;frame->ballistics.ping_valid=true;frame->ballistics.ping_ms=ping.milliseconds;frame->ballistics.measured_ping=true;}
    }
    try{frame->hud.user=name(local);}catch(...){}
    auto local_box=bounds(local);auto& hud=frame->hud;
    hud.position_x=(local_box[0]+local_box[3])*.5;hud.position_z=(local_box[2]+local_box[5])*.5;
    hud.position_world=current_world;hud.position_tick=frame->sample_tick;hud.position_valid=true;
    auto players=read_list(ref(current_world,plain?"Cmc":"nTc"));frame->total=static_cast<unsigned>(players.size());
    if(std::find(players.begin(),players.end(),local)==players.end())throw std::runtime_error("boxed local missing from world");
    for(Address player:players){
        if(!player||player==local)continue;
        try{
            if(!is_entity(player)||entity_world(player)!=current_world)throw std::runtime_error("wrong boxed entity world");
            auto b=bounds(player);Entity entity{player,{b[0],b[1],b[2]},{b[3],b[4],b[5]}};
            try{entity.name=name(player);}catch(...){}
            try{entity.item=held_item(player);}catch(...){}
            frame->entities.push_back(std::move(entity));
        }catch(...){++frame->failed;}
    }
    try{world_markers(current_world,local,*frame);}catch(...){}
    try{skin_materials(local,*frame);}catch(...){frame->skin_weapon.clear();frame->skin_textures.clear();}
    refresh_camera(*frame);
    if(world(mc)!=current_world||ref(mc,plain?"MF":"BJ")!=local)throw std::runtime_error("boxed world changed during read");
    return frame;
}

bool camera_capture_target(const float* target){
    if(auto_native::active)return auto_native::camera_target(target);
    if(!session.pid||!target)return false;
    // РњР°С‚СЂРёС‡РЅС‹Рµ Р±СѓС„РµСЂС‹ РєР°РјРµСЂС‹ Р»РµР¶Р°С‚ РІ СЃС‚Р°С‚РёС‡РµСЃРєРёС… СЃР»РѕС‚Р°С… РєР»Р°СЃСЃР°, Рё РёС… РЅРѕРјРµСЂР° РјРµРЅСЏСЋС‚СЃСЏ РїСЂРё
    // РѕР±РЅРѕРІР»РµРЅРёРё РєР»РёРµРЅС‚Р°, РїРѕСЌС‚РѕРјСѓ С†РµР»СЊ СЃСЂР°РІРЅРёРІР°РµС‚СЃСЏ СЃРѕ РІСЃРµРјРё СЃР»РѕС‚Р°РјРё, Р° РЅРµ СЃ РѕРґРЅРёРј.
    Address camera=0;
    try{camera=mirror(session.camera);}catch(...){return false;}
    for(unsigned offset:{0x70,0x74,0x78,0x7C,0x80,0x84,0x88,0x8C,0x90,0x94,0x98,0x9C}) {
        try {
            Address buffer=oop(camera+offset);
            if(!buffer||klass(buffer)!=session.direct_float)continue;
            if(read<uint32_t>(buffer+0x20)!=16)continue;
            if(read<Address>(buffer+0x10)==reinterpret_cast<Address>(target))return true;
        } catch(...) { }
    }
    return false;
}

void refresh_camera(Frame& frame) {
    if(auto_native::active){try{auto_native::camera(frame);}catch(...){frame.camera_valid=false;}return;}
    if(!session.pid)return;
    frame.camera_valid=false;
    try {
        Address mc=layout22::active?layout22::minecraft():oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
        if((layout22::active?layout22::world(mc):oop(mc+0x98))!=frame.world)throw std::runtime_error("world changed");
        Address renderer=layout22::active?layout22::renderer(mc):oop(mc+0x148);require_type(renderer,session.renderer);
        Address camera=mirror(session.camera);
        // РЎС‚Р°С‚РёС‡РµСЃРєРёРµ СЃР»РѕС‚С‹ РјР°С‚СЂРёС† РјРµРЅСЏСЋС‚СЃСЏ РїСЂРё РєР°Р¶РґРѕРј РѕР±РЅРѕРІР»РµРЅРёРё РєР»РёРµРЅС‚Р°, РїРѕСЌС‚РѕРјСѓ Р±СѓС„РµСЂС‹
        // СЂР°СЃРїРѕР·РЅР°СЋС‚СЃСЏ РїРѕ СЃРѕРґРµСЂР¶РёРјРѕРјСѓ: Сѓ РїСЂРѕРµРєС†РёРё m[11] = -1 Рё m[15] = 0, Сѓ modelview m[15] = 1.
        auto load=[&](unsigned offset,std::array<double,16>& target)->bool {
            try {
                Address buffer=oop(camera+offset);
                if(!buffer||klass(buffer)!=session.direct_float)return false;
                if(read<uint32_t>(buffer+0x20)!=16)return false;
                std::array<float,16> values{};
                if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+0x10)),sizeof(values)))return false;
                for(unsigned i=0;i<16;++i){if(!std::isfinite(values[i]))return false;target[i]=values[i];}
                return true;
            } catch(...) { return false; }
        };
        constexpr unsigned static_slots[]{0x70,0x74,0x78,0x7C,0x80,0x84,0x88,0x8C,0x90,0x94,0x98,0x9C};
        bool projection_found=false,view_found=false;
        std::array<double,16> candidate{};
        for(unsigned offset:static_slots) {
            if(!load(offset,candidate))continue;
            if(!projection_found&&std::abs(candidate[11]+1)<.01&&std::abs(candidate[15])<.01){frame.projection_matrix=candidate;projection_found=true;continue;}
            if(!view_found&&std::abs(candidate[15]-1)<.01){frame.camera_matrix=candidate;view_found=true;}
        }
        if(!projection_found||!view_found)throw std::runtime_error("camera matrices not found");
        bool viewport_found=false;
        for(unsigned offset:static_slots) {
            try {
                Address buffer=oop(camera+offset);
                if(!buffer||klass(buffer)!=session.direct_int)continue;
                std::array<int,4> values{};
                if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+0x10)),sizeof(values)))continue;
                if(values[0]!=0||values[1]!=0||values[2]<100||values[3]<100||values[2]>32768||values[3]>32768)continue;
                frame.viewport=values;viewport_found=true;break;
            } catch(...) { }
        }
        if(!viewport_found)throw std::runtime_error("viewport not found");
        if(frame.viewport[2]<1||frame.viewport[3]<1||frame.viewport[2]>32768||frame.viewport[3]>32768)throw std::runtime_error("invalid viewport");
        if(std::abs(frame.camera_matrix[15]-1)>.01||std::abs(frame.projection_matrix[11]+1)>.01||std::abs(frame.projection_matrix[15])>.01)throw std::runtime_error("invalid perspective");
        if(layout22::active)layout22::origins(renderer,frame);
        else {
            frame.origins[0]={read<double>(renderer+0x18),read<double>(renderer+0x20),read<double>(renderer+0x10)};
            frame.origins[1]={read<double>(renderer+0x38),read<double>(renderer+0x28),read<double>(renderer+0x30)};
        }
        for(const auto& origin:frame.origins)if(!std::isfinite(origin.x)||!std::isfinite(origin.y)||!std::isfinite(origin.z))throw std::runtime_error("invalid origin");
        frame.camera_valid=true;
    }catch(...){frame.camera_valid=false;}
}

std::shared_ptr<const Frame> sample() {
    if(auto_native::active)return auto_native::sample();
    if(layout22::boxed||layout22::plain)return sample24();
    if(layout22::active)return sample22();
    Address mc = oop(mirror(session.minecraft) + 0x70); require_type(mc, session.minecraft);
    Address world = oop(mc + 0x98), local = oop(mc + 0xD0), renderer = oop(mc + 0x148);
    if (!world || !local || !is_entity(local) || oop(local + 0x128) != world) throw std::runtime_error("waiting for world");
    require_type(renderer, session.renderer);
    auto result = std::make_shared<Frame>();
    result->sample_tick=GetTickCount64();
    try{
      Address screen=oop(mc+0x98);result->screen_open=screen!=0;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.chat){result->hud.chat_open=true;break;}type=read<Address>(type+session.super_offset);}}Address app=oop(mc+0x11C);require_type(app,session.app);Address settings=oop(app+0x78);require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address general=oop(data+16);require_type(general,session.general_settings);auto option=[&](unsigned offset,Address node_type,Address value_type){Address node=oop(general+offset);require_type(node,node_type);Address value=oop(node+(read<unsigned char>(node+13)?24:28));require_type(value,value_type);return value;};result->mouse_sensitivity=read<float>(option(16,session.float_node,session.boxed_float)+12);result->base_fov=read<float>(option(60,session.float_node,session.boxed_float)+12);result->invert_mouse=read<unsigned char>(option(20,session.boolean_node,session.boxed_boolean)+12)!=0;result->input_valid=std::isfinite(result->mouse_sensitivity)&&result->mouse_sensitivity>=0&&result->mouse_sensitivity<=1&&result->base_fov>=30&&result->base_fov<=170;}catch(...){}
    result->world=world;refresh_camera(*result);
    try{result->hud.user=player_name(local);}catch(...){}
    try{Address state=oop(mirror(session.metabolism_holder)+0x74);require_type(state,session.metabolism_state);Address data=oop(state+0x28);require_type(data,session.metabolism);auto& s=result->hud.status;s.health=read<int>(data+0xC);s.max_health=read<int>(data+0x10);s.hydration=read<int>(data+0x18);s.calories=read<int>(data+0x1C);s.comfort=read<int>(data+0x20);s.temperature=read<int>(data+0x24);s.humidity=read<int>(data+0x28);s.radiation=read<int>(data+0x2C);s.bleeding=read<int>(data+0x30);s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health&&s.comfort>=0&&s.comfort<=100&&s.humidity>=0&&s.humidity<=100&&s.radiation>=0&&s.radiation<100000&&s.bleeding>=0&&s.bleeding<100000;}catch(...){}

    result->origins[0] = { read<double>(renderer + 0x18), read<double>(renderer + 0x20), read<double>(renderer + 0x10) };
    result->origins[1] = { read<double>(renderer + 0x38), read<double>(renderer + 0x28), read<double>(renderer + 0x30) };
    try {Address profile=oop(mirror(session.fire_holder)+0x70);require_type(profile,session.fire_profile);auto& b=result->ballistics;b.speed_per_tick=read<float>(profile+88);b.gravity_per_tick=read<float>(profile+92);b.friction=read<float>(profile+96);b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1;if(oop(mirror(session.fire_holder)+0x70)!=profile)b.valid=false;}catch(...){}
    try {Address info=oop(local+0x2F4);require_type(info,session.network_info);Address profile=oop(info+0x34);require_type(profile,session.profile_class);Address local_profile=oop(local+0x2DC);require_type(local_profile,session.profile_class);Address id=oop(profile+0xC),local_id=oop(local_profile+0xC);if(id!=local_id&&(read<uint64_t>(id+16)!=read<uint64_t>(local_id+16)||read<uint64_t>(id+24)!=read<uint64_t>(local_id+24)))throw std::runtime_error("network profile differs");int ping=read<int>(info+0xC);result->ballistics.ping_ms=ping;result->ballistics.ping_valid=ping>0&&ping<=5000;}catch(...){}
    if(!result->ballistics.ping_valid){auto ping=latency::current();if(ping.valid){result->ballistics.ping_valid=true;result->ballistics.ping_ms=ping.milliseconds;result->ballistics.measured_ping=true;}}
    auto players = read_list(oop(world + 0x90)); result->total = static_cast<unsigned>(players.size());
    for (Address object : players) {
        if (!object || object == local) continue;
        try {
            if (!is_entity(object) || oop(object + 0x128) != world) throw std::runtime_error("wrong entity world");
            Address box = oop(object + 0x12C); require_type(box, session.bounds);
            std::array<double, 6> b{};
            if (!safe_copy(b.data(), reinterpret_cast<void*>(box + 16), sizeof(b))) throw std::runtime_error("unreadable AABB");
            // РџРѕСЂСЏРґРѕРє С€РµСЃС‚Рё double РІ СЂР°РјРєРµ РјРµРЅСЏРµС‚СЃСЏ РїСЂРё РѕР±РЅРѕРІР»РµРЅРёРё РєР»РёРµРЅС‚Р°. РўРµРєСѓС‰Р°СЏ СЃР±РѕСЂРєР°:
            // b1/b0/b2 вЂ” РјРёРЅРёРјСѓРј РїРѕ X/Y/Z, b3/b4/b5 вЂ” РјР°РєСЃРёРјСѓРј. РџСЂРѕРІРµСЂРєРё РЅРёР¶Рµ РїРѕР№РјР°СЋС‚ СЃР»РµРґСѓСЋС‰РёР№ СЃРґРІРёРі.
            Entity entity{ object, { b[2], b[5], b[3] }, { b[1], b[4], b[0] } };
            for (double n : b) if (!std::isfinite(n)) throw std::runtime_error("nonfinite AABB");
            if (entity.min.x > entity.max.x || entity.min.y > entity.max.y || entity.min.z > entity.max.z || entity.max.x - entity.min.x > 100 || entity.max.y - entity.min.y > 100 || entity.max.z - entity.min.z > 100) throw std::runtime_error("invalid AABB");
            if (oop(object + 0x12C) != box) throw std::runtime_error("AABB changed during read");
            try {entity.name=player_name(object);}catch(...){}
            try {read_held_item(object,entity);}catch(...){entity.item.clear();entity.ammo=-1;}
            result->entities.push_back(entity);
        } catch (...) { result->failed++; }
    }
    try{sample_world_markers(world,*result);}catch(...){}
    if (oop(mc + 0x98) != world || oop(mc + 0xD0) != local) throw std::runtime_error("world changed during read");
    return result;
}

namespace {std::atomic<bool> bindings_valid{false},override_active{false};}
bool movement_bindings_valid(){return bindings_valid.load();}bool movement_override_active(){return override_active.load();}
void update_screen_walk(bool menu,bool text,bool capture,bool focused){
 if(auto_native::active){try{override_active.store(auto_native::screen_walk(menu,text,capture,focused));bindings_valid.store(true);}catch(...){bindings_valid.store(false);override_active.store(false);}return;}
 if(layout22::boxed){bindings_valid.store(false);override_active.store(false);return;}
 if(layout22::active){try{override_active.store(layout22::screen_walk(menu,text,capture,focused));bindings_valid.store(true);}catch(...){bindings_valid.store(false);override_active.store(false);}return;}
 if(!session.pid)return;
 try{Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);Address local=oop(mc+0xD0),world=oop(mc+0x98);bool in_world=world&&local&&is_entity(local)&&oop(local+0x128)==world;Address app=oop(mc+0x11C);require_type(app,session.app);Address settings=oop(app+0x78);require_type(settings,session.settings);Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
 std::array<Address,7> objects{};std::array<int,7> keys{};for(unsigned i=0;i<7;++i){Address node=oop(category+12+i*4);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)throw std::runtime_error("invalid option state");Address value=oop(node+(temp?24:28));require_type(value,session.key_binding);if(read<unsigned char>(value+24)>1)throw std::runtime_error("invalid key state");objects[i]=value;keys[i]=client_gui::screen_walk::virtual_key(read<int>(value+12));}bindings_valid.store(true);client_gui::screen_walk::set_keys(keys);
 Address screen=oop(mc+0x78);bool container=false;if(screen){Address type=klass(screen);for(unsigned i=0;type&&i<32;++i){if(type==session.gui_container){container=true;break;}type=read<Address>(type+session.super_offset);}}
 // Native screens are allowed only for GuiContainer; client-menu input is isolated by our window procedure.
 bool allow=client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu&&in_world,container&&in_world,focused,text,capture});bool previous=override_active.load();bool free_camera=client_gui::freecam::active.load();if(free_camera)allow=false;
 if(!allow&&!previous&&!free_camera)return;override_active.store(true);bool handoff=in_world&&focused&&!screen&&!menu&&!text&&!capture;
 for(unsigned i=0;i<7;++i){unsigned char pressed=!free_camera&&(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0;require_type(objects[i],session.key_binding);if(!safe_copy(reinterpret_cast<void*>(objects[i]+24),&pressed,1))throw std::runtime_error("cannot update movement key");}override_active.store(allow||free_camera);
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
        Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
        Address local=oop(mc+0xD0),world=oop(mc+0x98);
        if(!local||!world||!is_entity(local)||oop(local+0x128)!=world) {reset();return;}
        Address current=oop(mc+0xA4);require_type(current,session.timer);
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
  if(sprint_owned&&sprint_key){try{require_type(sprint_key,session.key_binding);int key=client_gui::screen_walk::virtual_key(read<int>(sprint_key+12));if(!(GetAsyncKeyState(key)&0x8000)){unsigned char up=0;safe_copy(reinterpret_cast<void*>(sprint_key+24),&up,1);}}catch(...){}}
  sprint_owned=false;sprint_key=0;
 };
 try {
  if(restore||!a::auto_sprint){release_sprint();return;}
  Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
  Address local=oop(mc+0xD0),world=oop(mc+0x98);
  bool allowed=GetForegroundWindow()==client_gui::detail::game_window&&!client_gui::detail::menu_open.load()&&!oop(mc+0x98)&&!client_gui::freecam::active.load();
  if(!allowed||!local||!world||!is_entity(local)||oop(local+0x128)!=world){release_sprint();return;}
  Address app=oop(mc+0x11C);require_type(app,session.app);Address settings=oop(app+0x78);require_type(settings,session.settings);
  Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
  auto key_object=[&](unsigned offset){Address node=oop(category+offset);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)throw std::runtime_error("invalid movement option");Address value=oop(node+(temp?24:28));require_type(value,session.key_binding);return value;};
  auto down=[&](unsigned offset){Address value=key_object(offset);int key=client_gui::screen_walk::virtual_key(read<int>(value+12));return key&&(GetAsyncKeyState(key)&0x8000);};
  bool forward=down(12)&&!down(20),sneaking=down(32);
  if(a::auto_sprint&&forward&&!sneaking){Address value=key_object(36);if(sprint_key&&sprint_key!=value)release_sprint();sprint_key=value;unsigned char pressed=1;if(safe_copy(reinterpret_cast<void*>(value+24),&pressed,1)){sprint_owned=true;a::sprinting.store(true);}}
  else release_sprint();

 }catch(...){release_sprint();}
}
}
namespace {
void update_perspective(bool restore) {
 unsigned pending=client_gui::perspective::requests.exchange(0);if(!pending||restore)return;
 try {
  Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
  if(oop(mc+0x98)||!oop(mc+0xD0)||GetForegroundWindow()!=client_gui::detail::game_window)return;
  Address app=oop(mc+0x11C);require_type(app,session.app);Address settings=oop(app+0x78);require_type(settings,session.settings);
  Address data=oop(settings+24);require_type(data,session.main_settings);Address category=oop(data+40);require_type(category,session.key_category);
  Address node=oop(category+0xA0);require_type(node,session.key_node);unsigned temp=read<unsigned char>(node+13);if(temp>1)return;
  Address key=oop(node+(temp?24:28));require_type(key,session.key_binding);
  int count=read<int>(key+16);if(count<0||count>32)return;count+=static_cast<int>(std::min(pending,8u));safe_copy(reinterpret_cast<void*>(key+16),&count,4);
 }catch(...){}
}
}
namespace {
void update_hit_sound(bool restore){
 namespace h=client_gui::hit_feedback;
 static Address previous_object{};static uint64_t previous_stamp{};static bool primed=false;
 h::source_ready.store(false);
 if(restore){primed=false;previous_object=0;return;}
 try{
  Address object=session.hit_marker_object;if(!object)return;require_type(object,session.hit_marker);
  Address kind=oop(object+0xB4);require_type(kind,session.hit_marker_kind);
  uint64_t stamp=read<uint64_t>(object+0xA0),end=read<uint64_t>(object+0xA8);
  if(end<stamp||end-stamp>2000000000ULL)return;
  h::source_ready.store(true);
  if(!primed||previous_object!=object){previous_object=object;previous_stamp=stamp;primed=true;return;}
  if(stamp==previous_stamp)return;
  bool fresh=stamp>previous_stamp;previous_stamp=stamp;
  Address mc=oop(mirror(session.minecraft)+0x70);require_type(mc,session.minecraft);
  if(fresh&&oop(mc+0x98)&&oop(mc+0xD0)){bool head=false;try{head=java_string(oop(kind+16))=="Head";}catch(...){}client_gui::hit_notification::push(head);if(h::sound_enabled&&h::preview())h::played.fetch_add(1);}
 }catch(...){primed=false;}
}
}
void update_game_effects(bool restore){if(!session.pid)return;if(auto_native::active){auto_native::effects(restore);return;}if(layout22::boxed||layout22::plain){try{layout22::hit_sound(restore);}catch(...){client_gui::hit_feedback::source_ready.store(false);}try{layout22::update_recoil(restore);}catch(...){client_gui::detail::recoil_ready.store(false);}try{layout22::timer(restore);}catch(...){client_gui::timer::active.store(false);}try{layout22::world_time(restore);}catch(...){client_gui::ambience::time_ready.store(false);}if(layout22::plain)try{layout22::update_auto_sprint(restore);}catch(...){client_gui::movement_assist::sprinting.store(false);}return;}if(layout22::active){try{layout22::update_effects(restore);}catch(...){}return;}update_hit_sound(restore);update_perspective(restore);update_timer(restore);update_movement_assist(restore);client_gui::detail::recoil_ready.store(false);bool enabled=client_gui::detail::no_recoil_on&&!restore;
 if(!enabled){for(auto& pair:recoil_patches)restore_patch(pair.first,pair.second);}
 try{Address current=oop(mirror(session.fire_holder)+0x70);std::string key=profile_identity(current);auto found=recoil_patches.find(key);if(!enabled){if(found!=recoil_patches.end()){auto patch=found->second;patch.address=current;restore_patch(key,patch);}return;}
 std::array<float,6> values{};for(unsigned i=0;i<6;++i){values[i]=read<float>(current+recoil_offsets[i]);if(!std::isfinite(values[i])||std::abs(values[i])>1000)return;}if(found==recoil_patches.end()){if(recoil_patches.size()>256)return;recoil_patches.emplace(key,RecoilPatch{current,values});}else found->second.address=current;
 float zero=0;for(auto offset:recoil_offsets)if(!safe_copy(reinterpret_cast<void*>(current+offset),&zero,4))return;client_gui::detail::recoil_ready.store(true);
 }catch(...){}
 if(restore)recoil_patches.clear();
}

void update_weapon_effects(Address profile,bool restore){
 if(session.pid&&auto_native::active)auto_native::weapon_effects(profile,restore);
}

}
