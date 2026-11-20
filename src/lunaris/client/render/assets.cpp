#include "client/render/assets.hpp"
#include <Windows.h>
#include <filesystem>
#include <fstream>
namespace lunaris::assets {
std::wstring find(const std::wstring& relative) {
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&find),&self);
    wchar_t file[32768]{};GetModuleFileNameW(self,file,32768);
    auto directory=std::filesystem::path(file).parent_path();
    for(int i=0;i<5&&!directory.empty();++i){auto candidate=directory/L"assets"/relative;if(std::filesystem::is_regular_file(candidate))return candidate.wstring();directory=directory.parent_path();}
    return {};
}
std::wstring gameFile(const std::wstring& relative) {
    wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);
    auto candidate=std::filesystem::path(file).parent_path()/relative;
    return std::filesystem::is_regular_file(candidate)?candidate.wstring():std::wstring{};
}
bool read(const std::wstring& path,std::string& out) {
    std::ifstream file(std::filesystem::path(path),std::ios::binary);if(!file)return false;
    file.seekg(0,std::ios::end);auto length=file.tellg();if(length<=0||length>16*1024*1024)return false;
    out.resize(static_cast<std::size_t>(length));file.seekg(0);return static_cast<bool>(file.read(out.data(),length));
}
}
