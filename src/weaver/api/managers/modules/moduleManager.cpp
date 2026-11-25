#include "api/managers/modules/moduleManager.hpp"
#include <algorithm>
#include <cstring>
namespace weaver {
const char* categoryName(Category value) {
    const char* names[]{"Combat","Movement","Player","Visuals","Misc","Display","Friend"};
    int index=static_cast<int>(value);return index>=0&&index<7?names[index]:"?";
}
void Module::syncState() {bool now=enabled();if(now==lastEnabled_)return;lastEnabled_=now;if(now)onEnable();else onDisable();}
namespace modules {
namespace {std::vector<Module*> registry;}
void add(Module* value){if(value)registry.push_back(value);}
const std::vector<Module*>& all(){return registry;}
std::vector<Module*> inCategory(Category category){std::vector<Module*> out;for(auto* value:registry)if(value->category()==category)out.push_back(value);std::sort(out.begin(),out.end(),[](auto* a,auto* b){return std::strcmp(a->name(),b->name())<0;});return out;}
Module* find(const char* name){if(name)for(auto* value:registry)if(_stricmp(value->name(),name)==0)return value;return nullptr;}
void tickAll(){for(auto* value:registry)value->syncState();}
void logRegistered(){OutputDebugStringA("weaver: weaver GUI registry initialized\n");}
}
}
