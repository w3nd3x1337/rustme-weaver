#include "client/modules/combat/silent_entry.hpp"
#include <jni.h>
#include <filesystem>
#include <map>
#include <iostream>
#include <string>
#include <stdexcept>
#include <atomic>

namespace {
std::atomic<unsigned> calls{0},bad_arguments{0};
uintptr_t expected_method{};size_t yaw_offset{},pitch_offset{};
void callback(uintptr_t method,const uintptr_t* stack) noexcept {
    if(method!=expected_method||!stack[3]||!stack[2]||!stack[1]){++bad_arguments;return;}
    float yaw=42,pitch=-13;std::memcpy(reinterpret_cast<void*>(stack[3]+yaw_offset),&yaw,4);std::memcpy(reinterpret_cast<void*>(stack[3]+pitch_offset),&pitch,4);++calls;
}
void require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
std::map<std::string,size_t> method_offsets(HMODULE library){
    auto value=[&](const char* name){auto p=GetProcAddress(library,name);require(p!=nullptr,"Missing HotSpot structure export");return *reinterpret_cast<uint64_t*>(p);};
    auto symbol=GetProcAddress(library,"gHotSpotVMStructs");require(symbol!=nullptr,"No VMStructs export");
    auto table=*reinterpret_cast<unsigned char**>(symbol);
    auto stride=value("gHotSpotVMStructEntryArrayStride"),type=value("gHotSpotVMStructEntryTypeNameOffset"),name=value("gHotSpotVMStructEntryFieldNameOffset"),offset=value("gHotSpotVMStructEntryOffsetOffset");
    require(stride>=32&&stride<=128,"Invalid VMStructs stride");std::map<std::string,size_t> result;
    for(unsigned i=0;i<10000;++i){auto row=table+i*stride;auto t=*reinterpret_cast<const char**>(row+type);if(!t)break;
        if(std::strcmp(t,"Method"))continue;auto n=*reinterpret_cast<const char**>(row+name);if(n)result[n]=*reinterpret_cast<uint64_t*>(row+offset);}
    return result;
}
}
int wmain(int argc,wchar_t** argv){
    JavaVM* vm{};JNIEnv* env{};void* thunk{};uintptr_t method{};std::map<std::string,size_t> offsets;uintptr_t original_i2i{},original_from{};unsigned old_flags{};size_t flags_offset{};bool installed=false;
    try{
        require(argc==3,"Pass jvm.dll and fixture classpath");
        auto jvm_path=std::filesystem::path(argv[1]);SetDllDirectoryW(jvm_path.parent_path().parent_path().c_str());
        auto library=LoadLibraryW(jvm_path.c_str());require(library!=nullptr,"Could not load test JVM");
        auto create=reinterpret_cast<jint(JNICALL*)(JavaVM**,void**,void*)>(GetProcAddress(library,"JNI_CreateJavaVM"));require(create!=nullptr,"Missing JVM creation interface");
        std::string classpath="-Djava.class.path="+std::filesystem::path(argv[2]).u8string();
        JavaVMOption options[3]{{classpath.data(),nullptr},{const_cast<char*>("-Xms32m"),nullptr},{const_cast<char*>("-Xmx64m"),nullptr}};
        JavaVMInitArgs args{};args.version=JNI_VERSION_1_8;args.nOptions=3;args.options=options;args.ignoreUnrecognized=JNI_FALSE;
        require(create(&vm,reinterpret_cast<void**>(&env),&args)==JNI_OK&&env,"Test JVM startup failed");
        auto fixture=env->FindClass("SilentFixture");require(fixture&&!env->ExceptionCheck(),"Test fixture did not load");
        auto serialize=env->GetStaticMethodID(fixture,"serialize","(LSilentFixture$Packet;Ljava/lang/Object;Ljava/lang/Object;)V");
        require(serialize&&!env->ExceptionCheck(),"Serializer method lookup failed");method=*reinterpret_cast<uintptr_t*>(serialize);expected_method=method;
        offsets=method_offsets(library);
        for(auto name:{"_i2i_entry","_from_interpreted_entry","_code","_intrinsic_id"})require(offsets.count(name)!=0,"Missing Method metadata role");
        auto read_pointer=[&](const char* name){return *reinterpret_cast<uintptr_t*>(method+offsets.at(name));};
        require(read_pointer("_code")==0,"Fixture compiled before instrumentation");
        auto y=env->GetStaticMethodID(fixture,"yawOffset","()J"),p=env->GetStaticMethodID(fixture,"pitchOffset","()J");
        yaw_offset=static_cast<size_t>(env->CallStaticLongMethod(fixture,y));pitch_offset=static_cast<size_t>(env->CallStaticLongMethod(fixture,p));
        require(!env->ExceptionCheck()&&yaw_offset>=12&&pitch_offset>=12&&yaw_offset!=pitch_offset,"Packet field discovery failed");
        // JDK21's MethodFlags immediately precede the exported intrinsic-id field.
        flags_offset=offsets.at("_intrinsic_id")-4;old_flags=*reinterpret_cast<unsigned*>(method+flags_offset);
        require(old_flags<=0xffff,"Invalid JDK21 MethodFlags layout");
        InterlockedOr(reinterpret_cast<volatile LONG*>(method+flags_offset),0x1700);
        original_i2i=read_pointer("_i2i_entry");original_from=read_pointer("_from_interpreted_entry");require(original_i2i==original_from,"Fixture entry is compiled");
        thunk=client_gui::aim::silent::interpreter_thunk(reinterpret_cast<void*>(&callback),reinterpret_cast<void*>(original_i2i));require(thunk!=nullptr,"Thunk allocation failed");
        InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_i2i_entry")),thunk);
        InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_from_interpreted_entry")),thunk);installed=true;
        auto run=env->GetStaticMethodID(fixture,"run","(I)Z");require(run&&!env->ExceptionCheck(),"Run method lookup failed");
        auto result=env->CallStaticBooleanMethod(fixture,run,100000);
        if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();throw std::runtime_error("Java exception in intercepted serializer");}
        require(result==JNI_TRUE&&calls.load()==100000&&!bad_arguments.load(),"Serializer arguments or redirected fields incorrect");
        require(read_pointer("_code")==0,"Serializer compiled despite compilation guards");
        InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_from_interpreted_entry")),reinterpret_cast<void*>(original_from));
        InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_i2i_entry")),reinterpret_cast<void*>(original_i2i));
        *reinterpret_cast<unsigned*>(method+flags_offset)=old_flags;installed=false;
        auto unhooked=env->GetStaticMethodID(fixture,"unhooked","()Z");require(env->CallStaticBooleanMethod(fixture,unhooked)==JNI_TRUE&&!env->ExceptionCheck(),"Unhook did not restore original fields");
        vm->DestroyJavaVM();vm=nullptr;VirtualFree(thunk,0,MEM_RELEASE);thunk=nullptr;
        std::cout<<"PASS: 100000 real Java serialization calls, GC, compiler guards, redirected packet angles, unchanged camera and unhook restoration\n";return 0;
    }catch(const std::exception& error){
        if(installed){InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_from_interpreted_entry")),reinterpret_cast<void*>(original_from));InterlockedExchangePointer(reinterpret_cast<void* volatile*>(method+offsets.at("_i2i_entry")),reinterpret_cast<void*>(original_i2i));*reinterpret_cast<unsigned*>(method+flags_offset)=old_flags;}
        if(vm)vm->DestroyJavaVM();if(thunk)VirtualFree(thunk,0,MEM_RELEASE);std::cerr<<error.what()<<'\n';return 1;
    }
}
