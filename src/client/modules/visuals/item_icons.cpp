#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/item_icons.hpp"
#include <atomic>
namespace client_gui::items {
namespace {std::atomic<Resolver> resolve{nullptr};thread_local Icon current;}
void set_resolver(Resolver value){resolve.store(value);}
const Icon* find(const std::string& name) {
    auto callback=resolve.load();Icon candidate;
    if(!callback||!callback(name,candidate)||!glIsTexture(candidate.atlas))return nullptr;
    current=candidate;return &current;
}
void release(){current={};}
}
