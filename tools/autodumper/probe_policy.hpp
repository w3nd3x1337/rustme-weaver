#pragma once
#include <cstddef>
namespace read_probe {
// Remote entities may despawn between reading their list and their fields.
inline bool usable(bool camera,bool input,bool local,std::size_t decoded,std::size_t failed) {
    if(!camera||!input||!local)return false;
    if(!failed)return true;
    return decoded>0 && failed<=1+decoded/10;
}
}
