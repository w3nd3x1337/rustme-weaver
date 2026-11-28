#include <windows.h>
#include <jni.h>
#include <jvmti.h>
#include <array>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstring>

namespace {
HMODULE self{};
bool copy(void* destination,const void* source,size_t size){SIZE_T got{};return ReadProcessMemory(GetCurrentProcess(),source,destination,size,&got)&&got==size;}
bool executable(uintptr_t address,uintptr_t base,size_t size){
    if(address<base||address-base>=size)return false;
    MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(reinterpret_cast<void*>(address),&m,sizeof(m)))return false;
    auto p=m.Protect&0xff;return m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&(p==PAGE_EXECUTE||p==PAGE_EXECUTE_READ||p==PAGE_EXECUTE_READWRITE||p==PAGE_EXECUTE_WRITECOPY);
}
std::vector<JavaVM*> discover(HMODULE module,std::ofstream& log){
    const auto base=reinterpret_cast<uintptr_t>(module);
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!copy(&dos,module,sizeof(dos))||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0||dos.e_lfanew>0x100000||
       !copy(&nt,reinterpret_cast<void*>(base+dos.e_lfanew),sizeof(nt))||nt.Signature!=IMAGE_NT_SIGNATURE)return {};
    const auto size=nt.OptionalHeader.SizeOfImage;
    log<<"jvm timestamp="<<nt.FileHeader.TimeDateStamp<<" image="<<size<<std::endl;
    std::vector<JavaVM*> result;
    auto section=base+dos.e_lfanew+offsetof(IMAGE_NT_HEADERS64,OptionalHeader)+nt.FileHeader.SizeOfOptionalHeader;
    for(unsigned s=0;s<nt.FileHeader.NumberOfSections;++s){
        IMAGE_SECTION_HEADER h{};if(!copy(&h,reinterpret_cast<void*>(section+s*sizeof(h)),sizeof(h)))continue;
        if(!(h.Characteristics&IMAGE_SCN_MEM_READ)||(h.Characteristics&IMAGE_SCN_MEM_EXECUTE)||h.VirtualAddress>=size)continue;
        const size_t length=std::min<size_t>(h.Misc.VirtualSize,size-h.VirtualAddress);
        std::vector<unsigned char> bytes(length);if(!copy(bytes.data(),reinterpret_cast<void*>(base+h.VirtualAddress),length))continue;
        for(size_t offset=0;offset+sizeof(uintptr_t)<=length;offset+=sizeof(uintptr_t)){
            uintptr_t table{};std::memcpy(&table,bytes.data()+offset,sizeof(table));
            if(table<base||table-base>size-sizeof(uintptr_t)*8)continue;
            std::array<uintptr_t,8> entries{};if(!copy(entries.data(),reinterpret_cast<void*>(table),sizeof(entries)))continue;
            if(entries[0]||entries[1]||entries[2])continue;
            bool valid=true;for(unsigned i=3;i<8;++i)if(!executable(entries[i],base,size)){valid=false;break;}
            if(valid){auto candidate=reinterpret_cast<JavaVM*>(base+h.VirtualAddress+offset);log<<"Invocation candidate="<<candidate<<" table="<<reinterpret_cast<void*>(table)<<std::endl;result.push_back(candidate);}
        }
    }
    return result;
}
DWORD WINAPI inspect(void*){
    wchar_t path[32768]{};GetModuleFileNameW(self,path,32768);
    std::ofstream log(std::filesystem::path(path).replace_extension(L".log"));
    auto module=GetModuleHandleW(L"jvm.dll");if(!module){log<<"No JVM";return 1;}
    using Enumerate=jint(JNICALL*)(JavaVM**,jsize,jsize*);
    auto enumerate=reinterpret_cast<Enumerate>(GetProcAddress(module,"JNI_GetCreatedJavaVMs"));
    JavaVM* vm{};jsize count{};
    jint rc=enumerate?enumerate(&vm,1,&count):JNI_ERR;
    log<<"Enumeration="<<rc<<" count="<<count<<" vm="<<vm<<std::endl;
    if(rc!=JNI_OK||count!=1||!vm){
        auto candidates=discover(module,log);
        log<<"Read-only table candidates="<<candidates.size()<<"; unsupported runtime, no invocation attempted"<<std::endl;
        return 2;
    }
    JNIEnv* env{};rc=vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_6);log<<"JNI GetEnv="<<rc<<std::endl;
    if(rc!=JNI_EDETACHED&&rc!=JNI_OK)return 3;
    bool attached=rc==JNI_EDETACHED;
    if(attached){rc=vm->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env),nullptr);log<<"Attach="<<rc<<std::endl;}
    if(rc!=JNI_OK||!env)return 4;
    log<<"GetEnv RVA="<<std::hex<<(reinterpret_cast<uintptr_t>(vm->functions->GetEnv)-reinterpret_cast<uintptr_t>(module))<<std::dec<<std::endl;
    for(jint version:{JVMTI_VERSION_1_0,JVMTI_VERSION_1_1,JVMTI_VERSION_1_2,JVMTI_VERSION}){
        void* probe{};auto status=vm->GetEnv(&probe,version);log<<"JVMTI version="<<std::hex<<version<<std::dec<<" result="<<status<<std::endl;
        if(status==JNI_OK&&probe)reinterpret_cast<jvmtiEnv*>(probe)->DisposeEnvironment();
    }
    jvmtiEnv* ti{};rc=vm->GetEnv(reinterpret_cast<void**>(&ti),JVMTI_VERSION_1_2);log<<"JVMTI GetEnv="<<rc<<" env="<<ti<<std::endl;
    if(rc==JNI_OK&&ti){
        jvmtiCapabilities cap{};auto result=ti->GetPotentialCapabilities(&cap);
        log<<"Potential="<<result<<" retransform="<<cap.can_retransform_classes<<" bytecodes="<<cap.can_get_bytecodes<<" breakpoint="<<cap.can_generate_breakpoint_events<<" locals="<<cap.can_access_local_variables<<std::endl;
        jint n{};jclass* classes{};result=ti->GetLoadedClasses(&n,&classes);log<<"LoadedClasses="<<result<<" count="<<n<<std::endl;
        for(int i=0;i<n;++i){char* name{};if(ti->GetClassSignature(classes[i],&name,nullptr)==JVMTI_ERROR_NONE&&name){
            if(std::strstr(name,"FireShotPacketData")){log<<name<<std::endl;jint methods{};jmethodID* ids{};
                if(ti->GetClassMethods(classes[i],&methods,&ids)==JVMTI_ERROR_NONE){for(int k=0;k<methods;++k){char *mn{},*md{};if(ti->GetMethodName(ids[k],&mn,&md,nullptr)==JVMTI_ERROR_NONE){log<<"  "<<mn<<" "<<md<<std::endl;ti->Deallocate(reinterpret_cast<unsigned char*>(mn));ti->Deallocate(reinterpret_cast<unsigned char*>(md));}}if(ids)ti->Deallocate(reinterpret_cast<unsigned char*>(ids));}}
            ti->Deallocate(reinterpret_cast<unsigned char*>(name));}env->DeleteLocalRef(classes[i]);}
        if(classes)ti->Deallocate(reinterpret_cast<unsigned char*>(classes));ti->DisposeEnvironment();
    }
    if(attached)vm->DetachCurrentThread();log<<"Done"<<std::endl;return 0;
}
}
extern "C" __declspec(dllexport) DWORD WINAPI Start(void*){auto thread=CreateThread(nullptr,0,inspect,nullptr,0,nullptr);if(!thread)return 0;CloseHandle(thread);return 1;}
extern "C" __declspec(dllexport) DWORD WINAPI Stop(void*){return 1;}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,void*){if(reason==DLL_PROCESS_ATTACH){self=instance;DisableThreadLibraryCalls(instance);}return TRUE;}
