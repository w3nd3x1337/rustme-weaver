#pragma once

#include <algorithm>
#include <cstddef>
#include <type_traits>
#include <vector>

namespace lunaris::events {

enum Priority : int {
    Highest = -200,
    High = -100,
    Normal = 0,
    Low = 100,
    Lowest = 200,
};

struct Cancellable {
    bool cancelled = false;
    void cancel() { cancelled = true; }
};

namespace detail {

template <typename E>
struct Slot {
    void (*fn)(void* ctx, E& e);
    void* ctx;
    const bool* gate;
};

template <typename E>
struct Pending {
    Slot<E> slot;
    int priority;
    unsigned order;
};

inline const bool kAlwaysOn = true;

void registerBus(const char* name, std::size_t (*freezeFn)());
bool isFrozen();

template <typename E>
class Bus {
public:
    static inline const Slot<E>* data = nullptr;
    static inline std::size_t count = 0;

    static bool add(void (*fn)(void*, E&), void* ctx, int priority, const bool* gate) {
        if (isFrozen()) return false;
        auto& p = pending();
        if (p.empty()) registerBus(E::kName, &Bus::freeze);
        p.push_back({ { fn, ctx, gate ? gate : &kAlwaysOn }, priority, (unsigned)p.size() });
        return true;
    }

private:
    static std::vector<Pending<E>>& pending() {
        static std::vector<Pending<E>> v;
        return v;
    }
    static std::vector<Slot<E>>& storage() {
        static std::vector<Slot<E>> v;
        return v;
    }

    static std::size_t freeze() {
        auto& p = pending();
        std::sort(p.begin(), p.end(), [](const Pending<E>& a, const Pending<E>& b) {
            return a.priority != b.priority ? a.priority < b.priority : a.order < b.order;
        });
        auto& s = storage();
        s.clear();
        s.reserve(p.size());
        for (const auto& e : p) s.push_back(e.slot);
        p.clear();
        p.shrink_to_fit();
        count = s.size();
        data = s.data();
        return count;
    }
};

template <typename E, auto Method, typename C>
void memberThunk(void* ctx, E& e) {
    (static_cast<C*>(ctx)->*Method)(e);
}

template <typename E, void (*Fn)(E&)>
void freeThunk(void*, E& e) {
    Fn(e);
}

}

template <typename E, auto Method, typename C>
bool subscribe(C* obj, int priority = Normal, const bool* gate = nullptr) {
    return detail::Bus<E>::add(&detail::memberThunk<E, Method, C>, obj, priority, gate);
}

template <typename E, void (*Fn)(E&)>
bool subscribeFn(int priority = Normal, const bool* gate = nullptr) {
    return detail::Bus<E>::add(&detail::freeThunk<E, Fn>, nullptr, priority, gate);
}

template <typename E>
inline void dispatch(E& e) {
    const detail::Slot<E>* it = detail::Bus<E>::data;
    const detail::Slot<E>* const end = it + detail::Bus<E>::count;
    if constexpr (std::is_base_of_v<Cancellable, E>) {
        for (; it != end; ++it) {
            if (!*it->gate) continue;
            it->fn(it->ctx, e);
            if (e.cancelled) return;
        }
    } else {
        for (; it != end; ++it) {
            if (!*it->gate) continue;
            it->fn(it->ctx, e);
        }
    }
}

template <typename E>
inline bool hasListeners() {
    return detail::Bus<E>::count != 0;
}

struct BusInfo {
    const char* name;
    std::size_t listeners;
};

std::vector<BusInfo> freeze();
bool frozen();

}
