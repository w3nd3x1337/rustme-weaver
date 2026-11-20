#pragma once

#include "api/managers/modules/module.hpp"

namespace lunaris::modules {

void add(Module* m);
const std::vector<Module*>& all();
std::vector<Module*> inCategory(Category c);
Module* find(const char* name);

void tickAll();

void logRegistered();

struct Registrar {
    explicit Registrar(Module* m) { add(m); }
    };
}

#define LUNARIS_REGISTER_MODULE(Type)                                              \
    namespace {                                                                    \
    Type g_moduleInstance_##Type;                                                  \
    ::lunaris::modules::Registrar g_moduleRegistrar_##Type(&g_moduleInstance_##Type); \
    }
