#include "client/ui/Menu/guiState.hpp"
#include "client/ui/Menu/clickgui.hpp"
#include "backends/imgui_impl_win32.h"
namespace client_gui::detail {void render_menu(){lunaris::clickgui::draw(ImGui_ImplWin32_GetDpiScaleForHwnd(game_window),regular);}}
