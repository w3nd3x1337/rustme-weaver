#include "client/client.hpp"
#include "client/game/layout.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include <cstring>
#include <stdexcept>
namespace internal_client {void read_held_item(Address,Entity&);}
namespace {
using namespace internal_client;
struct Heap {
    unsigned char* data{};size_t used{};Session saved=session;
    Heap(){for(uintptr_t base=0x40000000;base<0x70000000&&!data;base+=0x1000000)data=static_cast<unsigned char*>(VirtualAlloc(reinterpret_cast<void*>(base),0x100000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!data)throw std::runtime_error("Cannot allocate item fixture");session={};session.pid=GetCurrentProcessId();session.oop_shift=3;session.klass_shift=3;}
    ~Heap(){client_gui::items::set_resolver(nullptr);session=saved;if(data)VirtualFree(data,0,MEM_RELEASE);}
    Address alloc(size_t size=128){Address out=reinterpret_cast<Address>(data+used);used+=(size+7)&~size_t(7);if(used>0x100000)throw std::runtime_error("Item fixture full");return out;}
    unsigned mapped(Address object,unsigned offset){
        using layout::Role;using layout::field;
        if(offset==8||!session.layout_version)return offset;
        if(offset==0x2E8)return field(Role::Player,offset);
        if(session.sprite_cache_owner&&object==mirror(session.sprite_cache_owner))return field(Role::SpriteOwnerStatic,offset);
        if(session.item_stack&&object==mirror(session.item_stack))return field(Role::ItemStackStatic,offset);
        uint32_t raw{};std::memcpy(&raw,reinterpret_cast<void*>(object+8),4);Address type=static_cast<Address>(raw)<<3;
        if(session.item_stack&&type==session.item_stack)return field(Role::ItemStack,offset);
        if(session.sprite&&type==session.sprite)return field(Role::Sprite,offset);
        return offset;
    }
    template<class T>void put(Address object,unsigned offset,T value){offset=mapped(object,offset);std::memcpy(reinterpret_cast<void*>(object+offset),&value,sizeof(value));}
    void ref(Address object,unsigned offset,Address value){put<uint32_t>(object,offset,static_cast<uint32_t>(value>>3));}
    Address type(){Address out=alloc(512),handle=alloc(),mirror=alloc(256);put<Address>(out,0x70,handle);put<Address>(handle,0,mirror);put<Address>(mirror,16,out);return out;}
    Address object(Address type,size_t size=128){Address out=alloc(size);ref(out,8,type);return out;}
    Address text(const char* value){size_t size=std::strlen(value);Address out=object(session.string_class),bytes=alloc(size+16);put<uint32_t>(bytes,12,static_cast<uint32_t>(size));std::memcpy(reinterpret_cast<void*>(bytes+16),value,size);ref(out,20,bytes);return out;}
    Address mirror(Address type){Address handle{};std::memcpy(&handle,reinterpret_cast<void*>(type+0x70),8);Address result{};std::memcpy(&result,reinterpret_cast<void*>(handle),8);return result;}
};
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
}
void verify_item_esp(){
    using namespace internal_client;
    for(unsigned version:{0u,20261121u}){
    Heap h;
    session.layout_version=version;
    session.string_class=h.type();session.item_stack=h.type();session.nbt_compound=h.type();session.nbt_map=h.type();session.nbt_string=h.type();session.nbt_int=h.type();
    Address empty=h.object(session.item_stack);h.ref(h.mirror(session.item_stack),0x74,empty);
    Address player=h.alloc(1024),stack=h.object(session.item_stack),compound=h.object(session.nbt_compound),map=h.object(session.nbt_map),keys=h.alloc(),values=h.alloc();
    h.ref(player,0x2E8,stack);h.ref(stack,0x34,compound);h.ref(compound,12,map);h.ref(map,40,keys);h.ref(map,44,values);h.put<uint32_t>(keys,12,2);h.put<uint32_t>(values,12,2);
    Address name=h.object(session.nbt_string),ammo=h.object(session.nbt_int);
    h.ref(keys,16,h.text("element_name"));h.ref(keys,20,h.text("ammo"));h.ref(values,16,name);h.ref(values,20,ammo);h.ref(name,12,h.text("sks"));h.put<int>(ammo,12,7);
    Entity entity;read_held_item(player,entity);require(entity.item=="sks"&&entity.ammo==7,"Main-hand NBT mismatch");
    h.ref(name,12,h.text("rock"));h.ref(keys,20,0);read_held_item(player,entity);require(entity.item=="rock"&&entity.ammo==-1,"Ammo leaked across item switch");
    h.ref(player,0x2E8,empty);read_held_item(player,entity);require(entity.item.empty()&&entity.ammo==-1,"Empty hand retained prior item");
    h.ref(player,0x2E8,0);entity.item="stale";read_held_item(player,entity);require(entity.item.empty(),"Null hand retained prior item");
    session.sprite_cache_owner=h.type();session.sprite_cache=h.type();session.resource_location=h.type();session.sprite_holder=h.type();session.sprite=h.type();session.linked_entry=h.type();
    Address owner=h.mirror(session.sprite_cache_owner),cache=h.object(session.sprite_cache),icon_map=h.alloc(),node=h.object(session.linked_entry),key=h.object(session.resource_location),holder=h.object(session.sprite_holder),sprite=h.object(session.sprite);
    h.ref(owner,0x7C,cache);h.ref(cache,16,icon_map);h.put<unsigned>(icon_map,20,1);h.ref(icon_map,52,node);h.ref(node,16,key);h.ref(node,20,holder);h.ref(key,16,h.text("textures/gui/icons/sks.png"));h.ref(holder,12,sprite);
    h.put<float>(sprite,24,.1f);h.put<float>(sprite,20,.2f);h.put<float>(sprite,28,.3f);h.put<float>(sprite,16,.4f);
    GLuint texture{};glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);h.put<unsigned>(sprite,12,texture);
    client_gui::items::set_resolver(&resolve_item_icon);
    auto* icon=client_gui::items::find("sks");require(icon&&icon->atlas==texture&&icon->u0==.1f&&icon->v0==.2f&&icon->u1==.3f&&icon->v1==.4f,"Live icon UV or atlas mismatch");
    h.put<float>(sprite,24,.15f);icon=client_gui::items::find("sks");require(icon&&icon->u0==.15f,"Atlas repack retained stale UV");
    require(!client_gui::items::find("rock"),"Unknown item reused another icon");
    h.ref(owner,0x7C,0);require(!client_gui::items::find("sks"),"Lost cache retained stale icon");h.ref(owner,0x7C,cache);
    h.put<float>(sprite,24,.8f);require(!client_gui::items::find("sks"),"Invalid UV accepted");
    glDeleteTextures(1,&texture);
    }
}
