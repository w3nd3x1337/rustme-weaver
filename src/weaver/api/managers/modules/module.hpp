#pragma once

#include "common.hpp"
#include "api/events/eventUtil.hpp"

#include <functional>
#include <memory>
#include <atomic>

namespace weaver {

enum class Category { Combat, Movement, Player, Visuals, Misc, Display, Friend, Count };
const char* categoryName(Category c);

enum class SettingType { Bool, Float, Int, Enum, List, Mode, Bind };

struct Setting {
    const char* name;
    const char* description;
    SettingType type;
    std::function<bool()> visible;
    Setting(const char* n, const char* d, SettingType t) : name(n), description(d), type(t) {}
    virtual ~Setting() = default;
};

struct BindSetting : Setting {
    std::atomic<int>* ref;
    BindSetting(const char* n, const char* d, std::atomic<int>* r)
        : Setting(n, d, SettingType::Bind), ref(r) {}
};

struct BoolSetting : Setting {
    bool* ref;
    BoolSetting(const char* n, const char* d, bool* r)
        : Setting(n, d, SettingType::Bool), ref(r) {}
};

struct FloatSetting : Setting {
    float* ref;
    float min, max;
    const char* format;
    FloatSetting(const char* n, const char* d, float* r, float lo, float hi, const char* fmt)
        : Setting(n, d, SettingType::Float), ref(r), min(lo), max(hi), format(fmt) {}
};

struct IntSetting : Setting {
    int* ref;
    int min, max;
    IntSetting(const char* n, const char* d, int* r, int lo, int hi)
        : Setting(n, d, SettingType::Int), ref(r), min(lo), max(hi) {}
};

struct EnumSetting : Setting {
    std::vector<const char*> options;
    std::function<int()> get;
    std::function<void(int)> set;
    EnumSetting(const char* n, const char* d) : Setting(n, d, SettingType::Enum) {}
};

struct ListSetting : Setting {
    u32* ref;
    std::vector<const char*> options;
    ListSetting(const char* n, const char* d, u32* r, std::vector<const char*> opts)
        : Setting(n, d, SettingType::List), ref(r), options(std::move(opts)) {}
    bool has(int i) const { return (*ref >> i) & 1u; }
    void flip(int i) { *ref ^= 1u << i; }
};

struct ModeSetting : Setting {
    std::vector<const char*> options;
    std::function<int()> get;
    std::function<void(int)> set;
    ModeSetting(const char* n, const char* d) : Setting(n, d, SettingType::Mode) {}
};

class Module {
public:
    Module(const char* name, const char* description, Category category)
        : name_(name), description_(description), category_(category) {}
    virtual ~Module() = default;

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    const char* name() const { return name_; }
    const char* description() const { return description_; }
    Category category() const { return category_; }

    virtual bool enabled() const { return *enabled_; }
    virtual void setEnabled(bool v) { *enabled_ = v; }
    void toggle() { setEnabled(!enabled()); }

    int key() const { return key_.load(); }
    void setKey(int vk) { key_ = vk; }

    virtual bool holdBind() const { return false; }
    void updateBind(bool down, bool pressed, bool allowed) {
        if (holdBind()) setEnabled(allowed && down);
        else if (allowed && pressed) toggle();
    }

    const std::vector<std::unique_ptr<Setting>>& settings() const { return settings_; }

    void syncState();

    virtual void onEnable() {}
    virtual void onDisable() {}
    virtual const char* status() const { return nullptr; }
    virtual void drawExtra() {}

protected:
    std::atomic<int>* keyRef() { return &key_; }
    void bindEnabled(bool* storage) { enabled_ = storage ? storage : &ownEnabled_; }

    template <typename E, auto Method, typename C>
    bool listen(C* self, int priority = events::Normal) {
        return events::subscribe<E, Method>(self, priority, &lastEnabled_);
    }

    BindSetting* addBind(const char* n, const char* d, std::atomic<int>* ref) {
        return push(std::make_unique<BindSetting>(n, d, ref));
    }
    BoolSetting* addBool(const char* n, const char* d, bool* ref) {
        return push(std::make_unique<BoolSetting>(n, d, ref));
    }
    FloatSetting* addFloat(const char* n, const char* d, float* ref, float lo, float hi,
                           const char* fmt = "%.2f") {
        return push(std::make_unique<FloatSetting>(n, d, ref, lo, hi, fmt));
    }
    IntSetting* addInt(const char* n, const char* d, int* ref, int lo, int hi) {
        return push(std::make_unique<IntSetting>(n, d, ref, lo, hi));
    }
    ListSetting* addList(const char* n, const char* d, u32* ref, std::vector<const char*> opts) {
        return push(std::make_unique<ListSetting>(n, d, ref, std::move(opts)));
    }
    template <typename E>
    ModeSetting* addMode(const char* n, const char* d, E* ref, std::vector<const char*> opts) {
        auto s = std::make_unique<ModeSetting>(n, d);
        s->options = std::move(opts);
        s->get = [ref] { return static_cast<int>(*ref); };
        s->set = [ref](int v) { *ref = static_cast<E>(v); };
        return push(std::move(s));
    }
    template <typename E>
    EnumSetting* addEnum(const char* n, const char* d, E* ref, std::vector<const char*> opts) {
        auto s = std::make_unique<EnumSetting>(n, d);
        s->options = std::move(opts);
        s->get = [ref] { return static_cast<int>(*ref); };
        s->set = [ref](int v) { *ref = static_cast<E>(v); };
        return push(std::move(s));
    }

private:
    template <typename S>
    S* push(std::unique_ptr<S> s) {
        S* p = s.get();
        settings_.push_back(std::move(s));
        return p;
    }

    const char* name_;
    const char* description_;
    Category category_;
    bool ownEnabled_ = false;
    bool* enabled_ = &ownEnabled_;
    bool lastEnabled_ = false;
    std::atomic<int> key_{0};
    std::vector<std::unique_ptr<Setting>> settings_;
};

} 
