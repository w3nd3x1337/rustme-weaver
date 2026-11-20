#pragma once

#include <cstdint>
namespace lunaris::game { struct SkinHead { int px=8; std::uint32_t face[4096]{},hat[4096]{}; }; }

namespace lunaris::hud {

namespace style {
struct Metrics;
}

namespace targethud {

struct Data {
    const char* name = "";
    bool hasHealth = false;
    bool wholeHealth = false;
    float health = 0.0f;
    float distance = 0.0f;
    const game::SkinHead* head = nullptr;
};

struct Size {
    float w = 0.0f;
    float h = 0.0f;
};

Size measure(const style::Metrics& m, const Data& d);

void draw(float x, float y, const style::Metrics& m, const Data& d, float hpFrac, float armorFrac,
          float alpha);

}
}
