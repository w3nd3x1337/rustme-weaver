#pragma once
#include <cmath>
namespace client_gui {
struct Health {
    float current{},maximum{};
    bool confirmed=false;
    bool valid() const {return confirmed&&std::isfinite(current)&&std::isfinite(maximum)&&maximum>0&&maximum<=100000&&current>=0&&current<=maximum;}
};
}
