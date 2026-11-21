#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/movement/timer.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/movement/freecam.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "client/render/layers.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/visuals/fullbright.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cfloat>
#include "client/render/ttf_font.hpp"
#include "client/ui/Menu/clickgui.hpp"
#include "client/ui/Menu/lunarisAdapter.hpp"
#include "client/ui/hud/style.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/movement/screenwalk.hpp"

namespace client_gui::detail {
float loaded_dpi=1;
bool load_fonts(ImGuiIO& io,float dpi) {
    io.FontDefault=nullptr;io.Fonts->Clear();
    lunaris::ttf::begin();
    regular=lunaris::ttf::add(io,lunaris::ttf::kUiFont,17*dpi);
    bold=regular;
    icons=lunaris::ttf::add(io,"lunaris_icons",16*dpi);
    lunaris::clickgui::loadAssets(io,dpi);lunaris::hud::style::loadAssets(io,dpi);
    lunaris::ttf::addRequested(io);
    if(!regular)regular=io.Fonts->AddFontDefault();
    if(!bold)bold=regular;
    io.FontDefault=regular;io.Fonts->TexDesiredWidth=2048;
    if(!io.Fonts->Build())return false;
    lunaris::ttf::bake(io);
    loaded_dpi=dpi;return true;
}

bool initialize(HDC dc, const std::filesystem::path& directory, std::atomic<bool>& esp_enabled) {
    game_window = WindowFromDC(dc); game_context = wglGetCurrentContext();
    if (!game_window || !game_context) return false;
    enabled = &esp_enabled;
    config_file = directory.empty() ? std::filesystem::path{} : directory/L"client.cfg";
    load_config();
    IMGUI_CHECKVERSION(); imgui_context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    if (!directory.empty()) { ini_file = (directory/L"layout.ini").string(); io.IniFilename = ini_file.c_str(); } else io.IniFilename = nullptr;
    if(!load_fonts(io,ImGui_ImplWin32_GetDpiScaleForHwnd(game_window)))return false;
    weaver_lunaris::initialize();
    ImGui::StyleColorsLight();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowBorderSize = 0; style.Colors[ImGuiCol_WindowBg] = {1,1,1,1};
    style.Colors[ImGuiCol_Border] = {.75f,.77f,.81f,1}; style.FrameRounding = 3;
    if (!ImGui_ImplWin32_InitForOpenGL(game_window)) { ImGui::DestroyContext(imgui_context); imgui_context = nullptr; return false; }
    if (!ImGui_ImplOpenGL3_Init("#version 130")) { ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(imgui_context); imgui_context = nullptr; return false; }
    WNDPROC previous = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(game_window,GWLP_WNDPROC));
    original_proc.store(previous);
    SetLastError(0);
    if (!SetWindowLongPtrW(game_window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(window_proc)) && GetLastError()) {
        original_proc.store(nullptr); ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(imgui_context); imgui_context = nullptr; return false;
    }
    initialized.store(true); return true;
}
}
namespace client_gui {
using namespace detail;
bool begin_frame(HDC dc, const std::filesystem::path& directory, std::atomic<bool>& esp_enabled) {
    if (!initialized.load() && !initialize(dc,directory,esp_enabled)) return false;
    if (game_context != wglGetCurrentContext() || game_window != WindowFromDC(dc)) return false;
    ImGui::SetCurrentContext(imgui_context);
    float dpi=ImGui_ImplWin32_GetDpiScaleForHwnd(game_window);
    if(std::abs(dpi-loaded_dpi)>.01f||lunaris::ttf::dirty()){ImGui_ImplOpenGL3_DestroyFontsTexture();if(!load_fonts(ImGui::GetIO(),dpi))return false;}
    process_events();weaver_lunaris::before_frame();update_cursor();
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();begin_layers();
    if (menu_open.load()) render_menu();
    weaver_lunaris::commit();
    screen_walk::update();render_overlay();
    return true;
}
void end_frame() {
    ImGui::Render();merge_layers(ImGui::GetDrawData());
    glPushAttrib(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glPopAttrib();
}
void shutdown() {
    if (!initialized.load() || game_context != wglGetCurrentContext()) return;
    freecam::reset();particles::clear();fastloot::release();saturation::shutdown();ambience::shutdown();items::release();screen_walk::release();fullbright::shutdown();release_arrow_texture();hands::shutdown();detach_input(); save_config();
    ImGui::SetCurrentContext(imgui_context);
    release_layers();ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(imgui_context);
    lunaris::ttf::release();weaver_lunaris::reset_capture();
    imgui_context=nullptr; initialized.store(false);
}
bool ready() { return initialized.load(); }
bool is_open() { return menu_open.load(); }
void set_open(bool value) { menu_open.store(value); }
}
