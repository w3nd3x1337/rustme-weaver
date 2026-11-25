#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "jni.h"
#include "jvmti.h"
#include <fstream>
#include <filesystem>
#include <string>
#include <vector>
#include <set>
HMODULE self;
DWORD WINAPI inspect(void*){
 wchar_t path[32768]{};GetModuleFileNameW(self,path,32768);auto root=std::filesystem::path(path).parent_path()/"jvm-inspect";std::filesystem::create_directories(root);std::ofstream log(root/"result.txt");
 auto module=GetModuleHandleW(L"jvm.dll");using GetVMs=jint(JNICALL*)(JavaVM**,jsize,jsize*);auto get=(GetVMs)GetProcAddress(module,"JNI_GetCreatedJavaVMs");if(!get){log<<"JNI unavailable";return 1;}
 JavaVM* vm=nullptr;jsize count=0;jint vmResult=get(&vm,1,&count);log<<"GetCreatedJavaVMs="<<vmResult<<" count="<<count<<" vm="<<(void*)vm<<std::endl;if(vmResult!=JNI_OK||count!=1||!vm){
 // Exact-build diagnostic fallback. Validate the invocation table before any call.
 auto base=reinterpret_cast<unsigned char*>(module);
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(base);
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
 if(nt->FileHeader.TimeDateStamp!=0x4840f811 || nt->OptionalHeader.SizeOfImage!=0x21e0000){log<<"Unsupported JVM build"<<std::endl;return 2;}
 auto candidate=reinterpret_cast<JavaVM*>(base+0xe6d248);
 auto table=reinterpret_cast<void**>(base+0xc5dcb0);
 const size_t offsets[]={0,0,0,0x414460,0x414c40,0x414c60,0x414d20,0x414f20};
 bool valid=*reinterpret_cast<void***>(candidate)==table;
 for(unsigned i=0;i<8&&valid;++i)valid=table[i]==(offsets[i]?base+offsets[i]:nullptr);
 if(!valid){log<<"Invocation table validation failed"<<std::endl;return 2;}
 vm=candidate;log<<"Validated internal invocation interface"<<std::endl;
 }
 JNIEnv* env=nullptr;if(vm->AttachCurrentThreadAsDaemon((void**)&env,nullptr)!=JNI_OK){log<<"Attach unavailable";return 3;}
 jvmtiEnv* ti=nullptr;auto result=vm->GetEnv((void**)&ti,JVMTI_VERSION_1_2);log<<"JVMTI="<<result<<std::endl;if(result!=JNI_OK){log<<"JVMTI unavailable; no reflection or runtime hooks attempted"<<std::endl;vm->DetachCurrentThread();return 4;}
 jvmtiCapabilities cap{};cap.can_get_bytecodes=1;cap.can_get_constant_pool=1;log<<"Capabilities="<<ti->AddCapabilities(&cap)<<std::endl;
 std::set<std::string> wanted={"Lru/rustme/network/gun/FireShotPacketData;","Lru/rustme/network/gun/FireShotPacketData$$serializer;","Lru/rustme/network/gun/BulletTracePacketData;","Lrustme/21811717039;","Lrustme/810286197226924;","Lrustme/39837081254761;","Lrustme/36636737441979;","Lrustme/9809992878;","Lrustme/24087832680472;","Lrustme/83814591371757;"};jint nc=0;jclass* classes=nullptr;auto ec=ti->GetLoadedClasses(&nc,&classes);log<<"GetLoadedClasses="<<ec<<" count="<<nc<<std::endl;
 for(int i=0;i<nc;++i){char* signature=nullptr;if(ti->GetClassSignature(classes[i],&signature,nullptr)!=JVMTI_ERROR_NONE)continue;std::string name=signature?signature:"";if(signature)ti->Deallocate((unsigned char*)signature);if(wanted.count(name)){
 std::string file=name.substr(1,name.size()-2);for(auto& c:file)if(c=='/')c='_';std::ofstream out(root/(file+".txt"));out<<name<<std::endl;
 jint nf=0;jfieldID* fields=nullptr;auto fe=ti->GetClassFields(classes[i],&nf,&fields);out<<"fields "<<fe<<' '<<nf<<std::endl;for(int j=0;j<nf;++j){char *n=nullptr,*s=nullptr;ti->GetFieldName(classes[i],fields[j],&n,&s,nullptr);out<<(n?n:"")<<' '<<(s?s:"")<<std::endl;if(n)ti->Deallocate((unsigned char*)n);if(s)ti->Deallocate((unsigned char*)s);}if(fields)ti->Deallocate((unsigned char*)fields);
 jint np=0,nb=0;unsigned char* cp=nullptr;auto pe=ti->GetConstantPool(classes[i],&np,&nb,&cp);out<<"pool "<<pe<<' '<<np<<' '<<nb<<std::endl;if(pe==JVMTI_ERROR_NONE){std::ofstream bin(root/(file+".pool"),std::ios::binary);bin.write((char*)cp,nb);ti->Deallocate(cp);}
 jint nm=0;jmethodID* methods=nullptr;auto me=ti->GetClassMethods(classes[i],&nm,&methods);out<<"methods "<<me<<' '<<nm<<std::endl;for(int j=0;j<nm;++j){char *n=nullptr,*s=nullptr;ti->GetMethodName(methods[j],&n,&s,nullptr);jint bytes=0;unsigned char* code=nullptr;auto be=ti->GetBytecodes(methods[j],&bytes,&code);out<<j<<' '<<(n?n:"")<<' '<<(s?s:"")<<" bytecodes="<<be<<" size="<<bytes<<std::endl;if(be==JVMTI_ERROR_NONE){std::ofstream bin(root/(file+"-"+std::to_string(j)+".code"),std::ios::binary);bin.write((char*)code,bytes);ti->Deallocate(code);}if(n)ti->Deallocate((unsigned char*)n);if(s)ti->Deallocate((unsigned char*)s);}if(methods)ti->Deallocate((unsigned char*)methods);log<<name<<" inspected"<<std::endl;}
 env->DeleteLocalRef(classes[i]);}
 if(classes)ti->Deallocate((unsigned char*)classes);ti->DisposeEnvironment();vm->DetachCurrentThread();log<<"Done"<<std::endl;return 0;
}
extern "C" __declspec(dllexport) DWORD WINAPI Start(void*){HANDLE t=CreateThread(nullptr,0,inspect,nullptr,0,nullptr);if(!t)return 0;CloseHandle(t);return 1;}
extern "C" __declspec(dllexport) DWORD WINAPI Stop(void*){return 1;}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,void*){if(why==DLL_PROCESS_ATTACH){self=h;DisableThreadLibraryCalls(h);}return TRUE;}
