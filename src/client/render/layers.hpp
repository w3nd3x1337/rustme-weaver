#pragma once
#include "imgui.h"
namespace client_gui {enum class Layer {Esp,Fov,Arrows,Hud,Count};ImDrawList* draw_layer(Layer);void begin_layers();void merge_layers(ImDrawData*);void release_layers();}
