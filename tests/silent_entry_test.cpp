#include "client/modules/combat/silent_entry.hpp"
#include <iostream>
#include <array>
#include <cstddef>

struct alignas(16) Registers {uint64_t gp[15];uint64_t flags;uint64_t xmm[16][2];uint32_t mxcsr;};
extern "C" {
Registers entry_before{},entry_after{};
alignas(16) uint64_t xmm_canaries[16][2]{};
uintptr_t observed_method{},observed_packet{},observed_encoder{},observed_descriptor{};
unsigned callback_count{};
void exercise_thunk(void* thunk,void* method,void* packet,unsigned skew);
void entry_original();void entry_callback();
}
static_assert(offsetof(Registers,xmm)==128&&offsetof(Registers,mxcsr)==384);
int main(){
    for(unsigned i=0;i<16;++i){xmm_canaries[i][0]=0x0102030405060708ULL+i;xmm_canaries[i][1]=0x1122334455667788ULL+i;}
    auto thunk=client_gui::aim::silent::interpreter_thunk(reinterpret_cast<void*>(&entry_callback),reinterpret_cast<void*>(&entry_original));
    if(!thunk){std::cerr<<"Executable thunk allocation failed\n";return 1;}
    int result=0;
    for(unsigned skew:{0u,1u}){
        entry_before={};entry_after={};
        exercise_thunk(thunk,reinterpret_cast<void*>(0x12345678),reinterpret_cast<void*>(0x123456789abcULL),skew);
        if(std::memcmp(&entry_before,&entry_after,sizeof(Registers))||observed_method!=0x12345678||observed_packet!=0x123456789abcULL||observed_encoder!=0x22334455||observed_descriptor!=0x33445566){
            std::cerr<<"Interpreter register/stack preservation failed at alignment "<<skew<<'\n';result=1;
            auto* a=reinterpret_cast<unsigned char*>(&entry_before);auto* b=reinterpret_cast<unsigned char*>(&entry_after);
            for(size_t i=0;i<sizeof(Registers);++i)if(a[i]!=b[i])std::cerr<<i<<":"<<unsigned(a[i])<<" -> "<<unsigned(b[i])<<'\n';
        }
    }
    if(callback_count!=2)result=1;
    VirtualFree(thunk,0,MEM_RELEASE);
    if(!result)std::cout<<"PASS: interpreter thunk preserves all GP/XMM registers, flags, MXCSR and Java arguments at both stack alignments\n";
    return result;
}
