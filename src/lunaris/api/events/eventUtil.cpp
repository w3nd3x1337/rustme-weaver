#include "api/events/eventUtil.hpp"

#include <atomic>

namespace lunaris::events {
namespace detail {
namespace {

struct Registered {
    const char* name;
    std::size_t (*freeze)();
};

std::vector<Registered>& buses() {
    static std::vector<Registered> v;
    return v;
}

std::atomic<bool> g_frozen{ false };

}

void registerBus(const char* name, std::size_t (*freezeFn)()) {
    buses().push_back({ name, freezeFn });
}

bool isFrozen() {
    return g_frozen.load(std::memory_order_relaxed);
}

}

std::vector<BusInfo> freeze() {
    std::vector<BusInfo> out;
    if (detail::g_frozen.exchange(true)) return out;
    for (const auto& b : detail::buses()) out.push_back({ b.name, b.freeze() });
    return out;
}

bool frozen() {
    return detail::isFrozen();
}

}
