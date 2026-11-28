#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace client_gui::aim::silent {
// The JVM interpreter does not use the Windows C++ calling convention. Preserve
// its register/FP state and real stack before entering a small native callback.
inline void* interpreter_thunk(void* callback,void* original) {
    if(!callback||!original)return nullptr;
    std::vector<unsigned char> code;
    auto emit=[&](std::initializer_list<unsigned char> bytes){code.insert(code.end(),bytes);};
    auto pointer=[&](void* value){auto p=reinterpret_cast<uintptr_t>(value);auto* bytes=reinterpret_cast<unsigned char*>(&p);code.insert(code.end(),bytes,bytes+8);};
    emit({0xf3,0x0f,0x1e,0xfa,0x9c,0x50,0x51,0x52,0x53,0x55,0x56,0x57});
    for(unsigned char reg=0x50;reg<=0x57;++reg)emit({0x41,reg});
    emit({0x49,0x89,0xe7}); // r15 = saved register stack
    emit({0x48,0x83,0xe4,0xf0,0x48,0x81,0xec,0x20,0x02,0x00,0x00});
    emit({0x48,0x0f,0xae,0x44,0x24,0x20}); // aligned FXSAVE64, after Windows shadow space
    emit({0x48,0x89,0xd9}); // rcx = original Method* in rbx
    emit({0x49,0x8d,0x97,0x80,0x00,0x00,0x00}); // rdx = actual interpreter entry rsp
    emit({0x48,0xb8});pointer(callback);emit({0xff,0xd0});
    emit({0x48,0x0f,0xae,0x4c,0x24,0x20,0x4c,0x89,0xfc});
    for(int reg=0x5f;reg>=0x58;--reg)emit({0x41,static_cast<unsigned char>(reg)});
    emit({0x5f,0x5e,0x5d,0x5b,0x5a,0x59,0x58,0x9d,0xff,0x25,0x00,0x00,0x00,0x00});pointer(original);
    auto* result=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!result)return nullptr;
    std::memcpy(result,code.data(),code.size());DWORD previous{};
    if(!VirtualProtect(result,4096,PAGE_EXECUTE_READ,&previous)){VirtualFree(result,0,MEM_RELEASE);return nullptr;}
    FlushInstructionCache(GetCurrentProcess(),result,code.size());return result;
}
}
