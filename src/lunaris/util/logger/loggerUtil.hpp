#pragma once
#include <Windows.h>
#include <sstream>
#include <string>
namespace lunaris::log {
inline void format(std::ostringstream& out,const char* text) {out<<text;}
template<class T,class... Rest>void format(std::ostringstream& out,const char* text,const T& first,const Rest&... rest) {
    const std::string source=text;const auto marker=source.find("{}");
    if(marker==std::string::npos){out<<source<<' '<<first;((out<<' '<<rest),...);return;}
    out<<source.substr(0,marker)<<first;format(out,source.c_str()+marker+2,rest...);
}
template<class... Args>void write(const char* level,const char* text,const Args&... args) {
    std::ostringstream out;out<<"[weaver/"<<level<<"] ";format(out,text,args...);out<<'\n';OutputDebugStringA(out.str().c_str());
}
}
#define LOG_INFO(...) ::lunaris::log::write("INFO",__VA_ARGS__)
#define LOG_OK(...) ::lunaris::log::write("OK",__VA_ARGS__)
#define LOG_WARN(...) ::lunaris::log::write("WARN",__VA_ARGS__)
#define LOG_ERR(...) ::lunaris::log::write("ERROR",__VA_ARGS__)
