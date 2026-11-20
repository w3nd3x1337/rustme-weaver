#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/item_icons.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <sstream>
namespace client_gui::items {
namespace {
std::unordered_map<std::string,Icon> table;
bool loaded=false;

// Карту "имя иконки -> страница атласа и UV" снимает биндер один раз за запуск игры:
// в ресурсах игры иконки зашифрованы, а в памяти уже сшиты в атласы, поэтому
// рисуем прямо из текстур игры. Формат: заголовок, затем строки "имя атлас u0 v0 u1 v1".
void load() {
    loaded=true;
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&load),&self);
    std::wstring module(32768,0);
    module.resize(GetModuleFileNameW(self,module.data(),static_cast<DWORD>(module.size())));
    if(module.empty())return;
    std::ifstream file(std::filesystem::path(module).parent_path()/L"icons.txt");
    if(!file)return;
    std::string header;
    if(!std::getline(file,header))return;
    std::istringstream metadata(header);
    std::string signature;unsigned version=0;DWORD pid=0;unsigned long long ticks=0;
    if(!(metadata>>signature>>version>>pid>>ticks)||signature!="WEAVER_ICONS"||version!=1||pid!=GetCurrentProcessId())return;
    FILETIME creation{},exit{},kernel{},user{};
    if(!GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user))return;
    ULARGE_INTEGER start{};start.LowPart=creation.dwLowDateTime;start.HighPart=creation.dwHighDateTime;
    if(start.QuadPart+504911232000000000ULL!=ticks)return;
    std::string name;unsigned atlas=0;Icon icon;
    while(file>>name>>atlas>>icon.u0>>icon.v0>>icon.u1>>icon.v1) {
        if(name.empty()||name.size()>64||!atlas)continue;
        if(!(icon.u0>=0&&icon.u1<=1&&icon.v0>=0&&icon.v1<=1&&icon.u1>icon.u0&&icon.v1>icon.v0))continue;
        icon.atlas=static_cast<GLuint>(atlas);
        if(table.size()<4096)table.emplace(name,icon);
    }
}
}

const Icon* find(const std::string& name) {
    if(!loaded)load();
    auto found=table.find(name);
    return found==table.end()||!glIsTexture(found->second.atlas)?nullptr:&found->second;
}

void release() { table.clear();loaded=false; }
}
