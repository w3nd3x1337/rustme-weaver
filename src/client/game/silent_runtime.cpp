#include "client/client.hpp"
#include "client/game/silent_runtime.hpp"
#include "client/modules/combat/silent_entry.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace internal_client {
bool safe_copy(void*,const void*,size_t) noexcept;
namespace silent_runtime {
namespace {
namespace s=client_gui::aim::silent;
template<class T>T read(Address p){T value{};if(!p||!safe_copy(&value,reinterpret_cast<void*>(p),sizeof(value)))return {};return value;}
bool executable(Address p){MEMORY_BASIC_INFORMATION m{};if(!p||!VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m)))return false;DWORD f=m.Protect&255;return m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&(f==PAGE_EXECUTE||f==PAGE_EXECUTE_READ||f==PAGE_EXECUTE_READWRITE);}
struct Binding {Address klass{},pool{},method{},cm{},original{},thunk{};unsigned yaw{},pitch{};uint32_t compressed{},owned_flags{};} binding,construction,profile_construction,profile_deserialization,profile_default;
std::atomic<bool> armed{false};
std::atomic<Address> published_constructor{0},published_serializer{0};
std::atomic<Address> published_profile_constructor{0};
std::atomic<Address> published_profile_deserializer{0};
std::atomic<Address> published_profile_default{0};
std::atomic<unsigned> callbacks{0};
Address known_vtable{},cursor{};std::vector<uint64_t> block;
ULONGLONG next{};
bool text(Address symbol,const char* expected){uint16_t length=read<uint16_t>(symbol+4);auto n=std::strlen(expected);if(length!=n||n>512)return false;char buffer[513]{};return safe_copy(buffer,reinterpret_cast<void*>(symbol+6),n)&&std::memcmp(buffer,expected,n)==0;}
bool symbol(Address pool,unsigned index,const char* expected){return index&&index<65536&&text(read<Address>(pool+72+index*8),expected);}
bool named_class(Address klass,Address pool){
    if(read<Address>(klass+session.pool_offset)!=pool)return false;
    auto index=read<uint16_t>(klass+session.name_index_offset);auto name=unsigned((read<uint64_t>(pool+72+index*8)>>16)&65535);
    return symbol(pool,name,"ru/rustme/network/gun/FireShotPacketData");
}
bool unsigned5(const std::vector<unsigned char>& b,size_t end,size_t& p,uint32_t& out){
    if(p>=end||!b[p])return false;out=b[p++]-1;if(out<191)return true;
    for(unsigned i=1;i<=4;++i){if(p>=end||!b[p])return false;uint32_t byte=b[p++]-1;out+=byte<<(6*i);if(byte<191)return true;}return true;
}
bool packet_fields(Address klass,Address pool,unsigned& yaw,unsigned& pitch){
    Address anchor=read<Address>(klass+0x238);unsigned expected=read<unsigned>(anchor);if(!anchor||!expected||expected>128)return false;
    for(size_t window:{size_t(4096),size_t(1024),size_t(256)}){
        if(anchor<window)continue;std::vector<unsigned char> bytes(window*2);
        if(!safe_copy(bytes.data(),reinterpret_cast<void*>(anchor-window),bytes.size()))continue;
        for(size_t at=0;at+8<bytes.size();at+=8){uint32_t n{};std::memcpy(&n,bytes.data()+at,4);if(n<4||n>bytes.size()-at-4)continue;
            size_t p=at+4,end=p+n;uint32_t count{},injected{};if(!unsigned5(bytes,end,p,count)||!unsigned5(bytes,end,p,injected)||count+injected!=expected)continue;
            unsigned y=0,t=0,proof=0;bool valid=true;
            for(unsigned i=0;i<count+injected;++i){uint32_t f[5]{};for(auto& v:f)if(!unsigned5(bytes,end,p,v))valid=false;if(!valid)break;
                if(f[2]>4096||f[3]>65535||f[4]>7){valid=false;break;}
                for(unsigned bit:{1u,2u,4u})if(f[4]&bit){uint32_t extra{};if(!unsigned5(bytes,end,p,extra))valid=false;}
                if(f[3]&8)continue;
                if(symbol(pool,f[0],"yaw")&&symbol(pool,f[1],"F"))y=f[2];
                if(symbol(pool,f[0],"pitch")&&symbol(pool,f[1],"F"))t=f[2];
                for(const char* name:{"revision","streamId","sequence","cadenceSlot","clientElapsedNanos"})if(symbol(pool,f[0],name)&&symbol(pool,f[1],"J"))++proof;
            }
            if(valid&&end>=p&&end-p<=8&&proof==5&&y>=12&&t>=12&&y!=t&&!(y%4)&&!(t%4)){yaw=y;pitch=t;return true;}
        }
    }
    return false;
}
void callback(Address method,const Address* stack) noexcept {
    struct Scope{Scope(){callbacks.fetch_add(1);}~Scope(){callbacks.fetch_sub(1);}} scope;
    if(!armed.load(std::memory_order_acquire))return;
    bool incoming_profile=method==published_profile_deserializer.load(std::memory_order_acquire)||method==published_profile_default.load(std::memory_order_acquire);
    if(incoming_profile||method==published_profile_constructor.load(std::memory_order_acquire)){
        Address profile{};if(!safe_copy(&profile,stack+(incoming_profile?37:35),sizeof(profile))||read<uint32_t>(profile+8)!=static_cast<uint32_t>((session.fire_profile-session.klass_base)>>session.klass_shift))return;
        auto count=s::received_profile_count.fetch_add(1,std::memory_order_relaxed);
        s::received_profiles[count%s::received_profiles.size()].store(profile,std::memory_order_release);return;
    }
    if(method==published_constructor.load(std::memory_order_acquire)){
        // Verified primary constructor (JJJJJFFIFD)V: 17 interpreter slots.
        // Change the two float arguments before the packet is initialized.
        // This does not alter the player's camera or unrelated arguments.
        Address packet{};if(!safe_copy(&packet,stack+17,sizeof(packet))||read<uint32_t>(packet+8)!=binding.compressed){s::rejected.fetch_add(1);return;}
        s::constructed.fetch_add(1,std::memory_order_relaxed);
        s::weapon_revision.store(read<uint64_t>(reinterpret_cast<Address>(stack+15)),std::memory_order_relaxed);
        s::weapon_stream.store(read<uint64_t>(reinterpret_cast<Address>(stack+13)),std::memory_order_relaxed);
        s::weapon_revision_tick.store(GetTickCount64(),std::memory_order_release);
        s::Angles original{read<float>(reinterpret_cast<Address>(stack+6)),read<float>(reinterpret_cast<Address>(stack+5))};
        s::construction_original.store(s::pack(original),std::memory_order_relaxed);
        if(stop_requested.load()||client_gui::detail::menu_open.load()||s::state.load()!=s::State::Ready){s::skipped_inactive.fetch_add(1);return;}
        s::Angles angles;auto status=s::read_current(angles);
        if(status!=s::ReadStatus::Ready){
            s::last_skip_clear_reason.store(s::clear_reason.load());
            switch(status){
            case s::ReadStatus::Disabled:s::skipped_disabled.fetch_add(1);break;
            case s::ReadStatus::Missing:s::skipped_missing.fetch_add(1);break;
            case s::ReadStatus::Expired:s::skipped_expired.fetch_add(1);break;
            case s::ReadStatus::Busy:s::skipped_busy.fetch_add(1);break;
            default:s::skipped_invalid.fetch_add(1);break;
            }
            return;
        }
        auto continuous=s::preserve_winding(angles,original);if(!continuous){s::skipped_invalid.fetch_add(1);return;}angles=*continuous;
        auto* arguments=const_cast<Address*>(stack);
        if(safe_copy(arguments+6,&angles.yaw,4)&&safe_copy(arguments+5,&angles.pitch,4)){
            s::last_written.store(s::pack(angles),std::memory_order_relaxed);s::last_shot_target.store(s::target_id.load(),std::memory_order_relaxed);s::early_redirected.fetch_add(1,std::memory_order_relaxed);s::redirected.fetch_add(1,std::memory_order_relaxed);
        }else s::write_failures.fetch_add(1);
        return;
    }
    if(method!=published_serializer.load(std::memory_order_acquire))return;
    Address packet{};if(!safe_copy(&packet,stack+3,sizeof(packet))||read<uint32_t>(packet+8)!=binding.compressed){s::rejected.fetch_add(1,std::memory_order_relaxed);return;}
    auto sample=s::captured.fetch_add(1,std::memory_order_relaxed);
    Address encoder{};if(safe_copy(&encoder,stack+2,sizeof(encoder)))s::encoder_klass.store(session.klass_base+(Address(read<uint32_t>(encoder+8))<<session.klass_shift),std::memory_order_relaxed);
    float yaw=read<float>(packet+binding.yaw),pitch=read<float>(packet+binding.pitch);
    s::serialized_angles.store(s::pack({yaw,pitch}),std::memory_order_relaxed);
    s::last_original.store(s::pack({yaw,pitch}),std::memory_order_relaxed);
    s::last_center.store(s::camera_angles.load(std::memory_order_acquire),std::memory_order_relaxed);
    if(!sample){s::first_original.store(s::pack({yaw,pitch}));s::first_center.store(s::last_center.load());}
#ifdef WEAVER_SILENT_TRACE_ONLY
    return;
#endif
    // Serialization observes the result. It must not rewrite an already
    // constructed shot independently from its earlier processing.
}
bool entry_proof(Address entry){
    // Generated interpreter entry must read this validated Method/ConstMethod
    // layout and the exact parameter/local slots before any entry is changed.
    unsigned char b[24]{};if(!executable(entry)||!safe_copy(b,reinterpret_cast<void*>(entry),sizeof(b)))return false;
    const unsigned char prefix[]{0x48,0x8b,0x53,0x58,0x0f,0xb7,0x4a,0x22,0x0f,0xb7,0x52,0x20};
    return std::memcmp(b,prefix,sizeof(prefix))==0;
}
bool install(Address cm){
    Address pool=binding.pool;if(read<Address>(cm+40)!=pool)return false;
    auto parameters=read<uint16_t>(cm+34),locals=read<uint16_t>(cm+32);auto fingerprint=read<uint64_t>(cm+16);
    bool early=parameters==17&&locals==17&&fingerprint==~uint64_t{};
    if(!early&&(parameters!=3||locals!=3||fingerprint!=0x1999d))return false;
    if(early){bool signature=false;auto count=read<unsigned>(pool+60);for(unsigned i=1;i<count&&!signature;++i)signature=symbol(pool,i,"(JJJJJFFIFD)V");if(!signature)return false;}
    auto& target=early?construction:binding;if(target.method)return false;
    unsigned words=read<unsigned>(cm+52);if(words<9||words>131072)return false;
    Address method=cm+size_t(words)*8;if(read<Address>(method+88)!=cm||read<unsigned>(method+24)!=(early?1u:0x1019u))return false;
    Address original=read<Address>(method+72);if(!entry_proof(original))return false;
    if(read<Address>(method+8)||read<Address>(method+16)!=original||(read<unsigned>(method+56)&0x80)){s::state.store(s::State::RestartRequired);return true;}
    auto old_flags=read<unsigned>(method+56);if(old_flags&~0xffffu)return false;
    constexpr unsigned inhibit=0x1700;InterlockedOr(reinterpret_cast<volatile LONG*>(method+56),inhibit);
    if(read<Address>(method+8)||read<Address>(method+16)!=original){InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(inhibit&~old_flags));s::state.store(s::State::RestartRequired);return true;}
    auto thunk=s::interpreter_thunk(reinterpret_cast<void*>(&callback),reinterpret_cast<void*>(original));
    if(!thunk){InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(inhibit&~old_flags));return false;}
    target.method=method;target.cm=cm;target.original=original;target.thunk=reinterpret_cast<Address>(thunk);target.owned_flags=inhibit&~old_flags;
    if(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+72),thunk,reinterpret_cast<void*>(original))!=reinterpret_cast<void*>(original)){
        InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(target.owned_flags));target.method=0;s::state.store(s::State::Invalidated);return true;
    }
    if(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+16),thunk,reinterpret_cast<void*>(original))!=reinterpret_cast<void*>(original)){
        InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+72),reinterpret_cast<void*>(original),thunk);s::state.store(s::State::Invalidated);return true;
    }
    (early?published_constructor:published_serializer).store(method,std::memory_order_release);
    armed.store(true,std::memory_order_release);
#ifdef WEAVER_SILENT_TRACE_ONLY
    s::state.store(s::State::Calibrating);
#else
    s::state.store(binding.method&&construction.method?s::State::Ready:s::State::Searching);
#endif
    log_line(early?"Silent shot construction connected without JNI/JVMTI":"Silent shot serializer observation connected without JNI/JVMTI");return true;
}
void profile_tick(){
    for(auto* target:{&profile_construction,&profile_deserialization,&profile_default})if(target->method){
        auto& b=*target;
        if(read<Address>(b.method+88)!=b.cm||read<Address>(b.method+8)||read<Address>(b.method+72)!=b.thunk||read<Address>(b.method+16)!=b.thunk){published_profile_constructor.store(0);s::profile_hook_state.store(4);}
    }
    if(profile_construction.method&&profile_deserialization.method&&profile_default.method)return;
    if(s::profile_hook_state.load()==3||!session.fire_profile)return;
    static Address scan=Address{1}<<35;static ULONGLONG next_profile{};
    auto now=GetTickCount64();if(now<next_profile)return;next_profile=now+20;
    Address pool=read<Address>(session.fire_profile+session.pool_offset);if(!pool)return;
    auto ci=read<uint16_t>(session.fire_profile+session.name_index_offset);auto ni=unsigned((read<uint64_t>(pool+72+ci*8)>>16)&65535);
    if(!symbol(pool,ni,"ru/rustme/network/gun/FireProfilePacketData"))return;
    bool signature=false;auto count=read<unsigned>(pool+60);
    for(unsigned i=1;i<count&&!signature;++i){auto pointer=read<Address>(pool+72+i*8);auto length=read<uint16_t>(pointer+4);if(length<90||length>400)continue;
        char bytes[401]{};if(!safe_copy(bytes,reinterpret_cast<void*>(pointer+6),length))continue;
        std::string value(bytes,length);
        signature=value.rfind("(JLjava/lang/String;Ljava/lang/String;L",0)==0&&value.find(";JIJJZFLru/rustme/gun/recoil/GunRecoil;FFFFFFFFFFIIIFFFFJ)V")!=std::string::npos;
    }
    if(!signature)return;
    static std::vector<Address> data(131072);size_t budget=8*1024*1024;auto deadline=now+2;
    while(budget&&GetTickCount64()<=deadline){MEMORY_BASIC_INFORMATION region{};if(!VirtualQuery(reinterpret_cast<void*>(scan),&region,sizeof(region))){scan=Address{1}<<35;next_profile=now+250;return;}
        Address end=reinterpret_cast<Address>(region.BaseAddress)+region.RegionSize;if(end<=scan){scan=Address{1}<<35;return;}
        auto protection=region.Protect&255;if(region.State!=MEM_COMMIT||region.Type!=MEM_PRIVATE||region.Protect&PAGE_GUARD||(protection!=PAGE_READWRITE&&protection!=PAGE_WRITECOPY)){scan=end;continue;}
        auto amount=std::min<size_t>(end-scan,data.size()*sizeof(Address));
        if(safe_copy(data.data(),reinterpret_cast<void*>(scan),amount))for(size_t i=0;i+8<=amount;i+=8){if(data[i/8]!=pool||scan+i<40)continue;
            Address cm=scan+i-40;auto words=read<unsigned>(cm+52);
            auto params=read<uint16_t>(cm+34);bool incoming=params==37;
            if((params!=35&&!incoming)||read<uint16_t>(cm+32)!=params||read<uint64_t>(cm+16)!=~uint64_t{}||words<9||words>131072)continue;
            Address method=cm+size_t(words)*8;if(read<Address>(method+88)!=cm||read<unsigned>(method+24)!=(incoming?0x1001u:1u))continue;
            if(method==profile_construction.method||method==profile_deserialization.method||method==profile_default.method)continue;
            auto& target=incoming?(profile_deserialization.method?profile_default:profile_deserialization):profile_construction;if(target.method)continue;
            auto original=read<Address>(method+72);if(!entry_proof(original))continue;
            auto flags=read<unsigned>(method+56);if(flags>65535)continue;
            if(read<Address>(method+8)||read<Address>(method+16)!=original||flags&0x80){s::profile_hook_state.store(3);return;}
            constexpr unsigned inhibit=0x1700;auto owned=inhibit&~flags;InterlockedOr(reinterpret_cast<volatile LONG*>(method+56),inhibit);
            if(read<Address>(method+8)||read<Address>(method+16)!=original){InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(owned));s::profile_hook_state.store(3);return;}
            auto thunk=s::interpreter_thunk(reinterpret_cast<void*>(&callback),reinterpret_cast<void*>(original));if(!thunk){InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(owned));return;}
            target.method=method;target.cm=cm;target.original=original;target.thunk=reinterpret_cast<Address>(thunk);target.owned_flags=owned;
            if(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+72),thunk,reinterpret_cast<void*>(original))!=reinterpret_cast<void*>(original)||InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+16),thunk,reinterpret_cast<void*>(original))!=reinterpret_cast<void*>(original)){
                InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(method+72),reinterpret_cast<void*>(original),thunk);InterlockedAnd(reinterpret_cast<volatile LONG*>(method+56),~LONG(owned));target={};s::profile_hook_state.store(4);return;
            }
            (incoming?(&target==&profile_default?published_profile_default:published_profile_deserializer):published_profile_constructor).store(method,std::memory_order_release);armed.store(true,std::memory_order_release);s::profile_hook_state.store(profile_construction.method&&profile_deserialization.method&&profile_default.method?2:1);log_line(incoming?"Additional weapon profile constructor tracker connected":"Weapon profile creation tracker connected");scan+=i+8;return;
        }
        scan+=amount;budget=budget>amount?budget-amount:0;
    }
}
}
void tick(){
#ifdef WEAVER_LIVE_READ_TEST
    return;
#else
    if(stop_requested.load())return;
    profile_tick();
    for(auto* target:{&binding,&construction})if(target->method)
        if(read<Address>(target->method+88)!=target->cm||read<Address>(target->method+8)||read<Address>(target->method+72)!=target->thunk||read<Address>(target->method+16)!=target->thunk){armed.store(false);s::clear();s::state.store(s::State::Invalidated);return;}
    if(s::state.load()==s::State::Invalidated||binding.method&&construction.method)return;
    if(s::state.load()==s::State::RestartRequired)return;
    if(session.pool_offset!=0x128||session.name_index_offset!=0x1c8){s::state.store(s::State::Unsupported);return;}
    auto now=GetTickCount64();if(now<next)return;next=now+20;
    if(!known_vtable){auto pool=read<Address>(session.minecraft+session.pool_offset);known_vtable=read<Address>(pool);if(!known_vtable)return;block.resize(1024*1024/8);cursor=Address{1}<<35;}
    auto deadline=now+2;size_t budget=8*1024*1024;
    while(budget&&GetTickCount64()<=deadline){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(cursor),&m,sizeof(m))){cursor=Address{1}<<35;next=now+250;break;}
        Address end=reinterpret_cast<Address>(m.BaseAddress)+m.RegionSize;if(end<=cursor){cursor=Address{1}<<35;break;}
        DWORD protection=m.Protect&255;
        if(m.State!=MEM_COMMIT||m.Type!=MEM_PRIVATE||(m.Protect&PAGE_GUARD)||(protection!=PAGE_READWRITE&&protection!=PAGE_WRITECOPY)){cursor=end;continue;}
        size_t amount=std::min<size_t>(end-cursor,block.size()*8);
        if(safe_copy(block.data(),reinterpret_cast<void*>(cursor),amount))for(size_t p=0;p+8<=amount;p+=8){Address word=block[p/8],address=cursor+p;
            if(!binding.pool&&word==known_vtable){Address klass=read<Address>(address+24);unsigned length=read<unsigned>(address+60);
                if(length>=2&&length<=65535&&read<unsigned>(read<Address>(address+8))==length&&named_class(klass,address)){
                    unsigned yaw{},pitch{};if(!packet_fields(klass,address,yaw,pitch))continue;
                    binding.klass=klass;binding.pool=address;binding.yaw=yaw;binding.pitch=pitch;binding.compressed=static_cast<uint32_t>((klass-session.klass_base)>>session.klass_shift);s::state.store(s::State::Searching);
                }
            }
            if(binding.pool&&word==binding.pool&&address>=40&&install(address-40)){cursor=address+8;return;}
        }
        cursor+=amount;budget=budget>amount?budget-amount:0;
    }
    if(!binding.pool)s::state.store(s::State::WaitingForShot);
#endif
}
void stop(){
    armed.store(false);s::clear();
    while(callbacks.load())Sleep(1);
    published_constructor.store(0);published_serializer.store(0);published_profile_constructor.store(0);published_profile_deserializer.store(0);published_profile_default.store(0);
    for(auto* target:{&binding,&construction,&profile_construction,&profile_deserialization,&profile_default})if(target->method&&read<Address>(target->method+88)==target->cm){
        auto thunk=reinterpret_cast<void*>(target->thunk),original=reinterpret_cast<void*>(target->original);
        InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(target->method+16),original,thunk);
        InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(target->method+72),original,thunk);
        InterlockedAnd(reinterpret_cast<volatile LONG*>(target->method+56),~LONG(target->owned_flags));
    }
    // A Java thread may already hold an entry pointer. Keep its tiny executable
    // allocation alive until process exit, with the callback disarmed.
    binding={};construction={};profile_construction={};profile_deserialization={};profile_default={};known_vtable=cursor=next=0;block.clear();s::state.store(s::State::Searching);
}
}
}
