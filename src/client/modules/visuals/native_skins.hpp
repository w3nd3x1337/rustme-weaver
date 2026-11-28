#pragma once
#include <windows.h>
#include <gl/GL.h>
#include <atomic>
#include <string>
#include <vector>
#include <cstdint>
#include "client/modules/visuals/native_skin_catalog.hpp"
namespace client_gui::native_skins {
inline bool enabled=false;
inline int weapon=0;
inline std::vector<int> selected(catalog.size(),0);
inline std::atomic<unsigned> bindings{0},mismatches{0},uploads{0},restores{0};
inline std::atomic<unsigned> signature_matches{0},signature_scanned{0};
inline std::atomic<bool> ready{false};
inline std::atomic<bool> direct_remap{false};
struct Target {std::string weapon;std::vector<unsigned> textures;};
struct Image {unsigned width{},height{};std::vector<unsigned char> pixels;};
const Image* image(unsigned resource);
std::vector<const char*> weapon_names();
std::vector<const char*> variant_names(size_t index);
void initialize();void save();
void begin(const Target& target,bool allowed);
GLuint remap(GLenum target,GLuint original);
void end();void shutdown();
}
