#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "jni.h"
#include "outbound-hook.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <atomic>

namespace {
HMODULE module{};
std::atomic<bool> active{false};
std::string string_value(JNIEnv* env,jstring value){if(!value)return {};const char* text=env->GetStringUTFChars(value,nullptr);std::string out=text?text:"";if(text)env->ReleaseStringUTFChars(value,text);return out;}
bool error(JNIEnv* env,std::ofstream& log,const char* stage){
 if(!env->ExceptionCheck())return false;
 auto exception=env->ExceptionOccurred();env->ExceptionClear();auto type=env->FindClass("java/lang/Throwable");auto method=type?env->GetMethodID(type,"toString","()Ljava/lang/String;"):nullptr;
 auto description=method?(jstring)env->CallObjectMethod(exception,method):nullptr;
 if(env->ExceptionCheck())env->ExceptionClear();
 log<<stage<<": "<<string_value(env,description)<<std::endl;return true;
}
jclass load(JNIEnv* env,jobject loader,const char* name){
 auto type=env->FindClass("java/lang/ClassLoader");auto method=env->GetMethodID(type,"loadClass","(Ljava/lang/String;)Ljava/lang/Class;");
 auto text=env->NewStringUTF(name);return (jclass)env->CallObjectMethod(loader,method,text);
}
DWORD WINAPI inspect(void*){
 wchar_t file[32768]{};GetModuleFileNameW(module,file,32768);auto directory=std::filesystem::path(file).parent_path();std::ofstream log(directory/L"silent-probe.txt");
 auto library=GetModuleHandleW(L"jvm.dll");if(!library){log<<"JVM missing";active.store(false);return 1;}
 auto base=(uintptr_t)library;auto vm=(JavaVM*)(base+0xE6D248);
 MEMORY_BASIC_INFORMATION info{};if(!VirtualQuery(vm,&info,sizeof(info))||info.State!=MEM_COMMIT||!vm->functions||(uintptr_t)vm->functions!=base+0xC5DCB0||(uintptr_t)vm->functions->GetEnv!=base+0x414D20){log<<"JVM layout mismatch";active.store(false);return 2;}
 JNIEnv* env=nullptr;jint attached=vm->AttachCurrentThreadAsDaemon((void**)&env,nullptr);log<<"Attach="<<attached<<" env="<<(void*)env<<std::endl;if(attached!=JNI_OK||!env){active.store(false);return 3;}
 env->PushLocalFrame(512);
 log<<"JNI version="<<std::hex<<env->GetVersion()<<std::dec<<std::endl;
 auto threadClass=env->FindClass("java/lang/Thread");auto getThreads=threadClass?env->GetStaticMethodID(threadClass,"getAllStackTraces","()Ljava/util/Map;"):nullptr;
 if(error(env,log,"Thread API")||!getThreads){env->PopLocalFrame(nullptr);vm->DetachCurrentThread();active.store(false);return 4;}
 auto map=env->CallStaticObjectMethod(threadClass,getThreads);auto mapClass=env->FindClass("java/util/Map");auto keySet=env->GetMethodID(mapClass,"keySet","()Ljava/util/Set;");auto set=env->CallObjectMethod(map,keySet);auto setClass=env->FindClass("java/util/Set");auto toArray=env->GetMethodID(setClass,"toArray","()[Ljava/lang/Object;");auto threads=(jobjectArray)env->CallObjectMethod(set,toArray);
 auto contextLoader=env->GetMethodID(threadClass,"getContextClassLoader","()Ljava/lang/ClassLoader;");
 jobject loader=nullptr;jclass minecraft=nullptr;
 if(!error(env,log,"Enumerate threads"))for(jsize i=0;i<env->GetArrayLength(threads);i++){
  auto thread=env->GetObjectArrayElement(threads,i);auto candidate=env->CallObjectMethod(thread,contextLoader);if(env->ExceptionCheck()){env->ExceptionClear();continue;}if(!candidate)continue;
  auto type=load(env,candidate,"rustme.4645244408683");if(env->ExceptionCheck()){env->ExceptionClear();continue;}if(type){loader=candidate;minecraft=type;break;}
 }
 log<<"Game loader="<<(void*)loader<<" class="<<(void*)minecraft<<std::endl;
 if(loader){
  auto hook=env->DefineClass("weaver/bridge/OutboundHookV1",loader,(const jbyte*)outbound_hook_bytes,sizeof(outbound_hook_bytes));
  if(!error(env,log,"Define outbound hook"))log<<"Outbound class defined="<<(void*)hook<<std::endl;
  auto holder=load(env,loader,"rustme.704460285967746");
  if(!error(env,log,"Network holder")&&holder){auto field=env->GetStaticFieldID(holder,"boolean","Lrustme/157260770138;");if(!error(env,log,"Network root field")&&field){auto network=env->GetStaticObjectField(holder,field);if(network){auto type=env->GetObjectClass(network);auto channelField=env->GetFieldID(type,"break","Lio/netty/channel/Channel;");if(!error(env,log,"Channel field")&&channelField){auto channel=env->GetObjectField(network,channelField);log<<"Channel="<<(void*)channel<<std::endl;if(channel){auto channelType=env->FindClass("io/netty/channel/Channel");if(env->ExceptionCheck()){env->ExceptionClear();channelType=load(env,loader,"io.netty.channel.Channel");}auto pipelineMethod=env->GetMethodID(channelType,"pipeline","()Lio/netty/channel/ChannelPipeline;");auto pipeline=env->CallObjectMethod(channel,pipelineMethod);auto pipelineType=load(env,loader,"io.netty.channel.ChannelPipeline");auto namesMethod=env->GetMethodID(pipelineType,"names","()Ljava/util/List;");auto names=env->CallObjectMethod(pipeline,namesMethod);auto objectType=env->FindClass("java/lang/Object");auto toString=env->GetMethodID(objectType,"toString","()Ljava/lang/String;");auto text=(jstring)env->CallObjectMethod(names,toString);if(!error(env,log,"Pipeline names"))log<<"Pipeline="<<string_value(env,text)<<std::endl;}}}}}
 }
 env->PopLocalFrame(nullptr);vm->DetachCurrentThread();log<<"Done"<<std::endl;active.store(false);return 0;
}
}
extern "C" __declspec(dllexport) DWORD WINAPI Start(void*){if(active.exchange(true))return 2;auto thread=CreateThread(nullptr,0,inspect,nullptr,0,nullptr);if(!thread){active.store(false);return 0;}CloseHandle(thread);return 1;}
extern "C" __declspec(dllexport) DWORD WINAPI Stop(void*){return 1;}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,void*){if(reason==DLL_PROCESS_ATTACH){module=instance;DisableThreadLibraryCalls(instance);}return TRUE;}
