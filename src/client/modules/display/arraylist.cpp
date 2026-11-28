#include "client/render/layers.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include <algorithm>
#include <cfloat>
#include "client/modules/display/hud.hpp"
#include "client/render/ttf_font.hpp"
#include "util/color/themeUtil.hpp"
#include "backends/imgui_impl_win32.h"
#include <cmath>
namespace client_gui::detail {
void render_overlay() {
 client_gui::display::draw();
 auto* draw=client_gui::draw_layer(client_gui::Layer::Hud);
 const float dpi=loaded_dpi;
 if(hud&&!watermark_on) {
  ImVec2 position=menu_open.load()?ImVec2{std::round(14*dpi),std::round(ImGui::GetIO().DisplaySize.y-28*dpi)}:ImVec2{std::round(14*dpi),std::round(12*dpi)};
  auto* font=weaver::ttf::at(bold,std::round(18*dpi));
  draw->AddText(font,font->FontSize,position,weaver::theme::p().accent.u32(),"weaver");
 }
}
}
