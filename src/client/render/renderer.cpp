#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/ui/Menu/umbrella/island_blur.hpp"
#include "client/ui/Menu/skeet_native.hpp"
#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/visuals/saturation.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include "client/render/renderer.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/visuals/chams.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/render/layers.hpp"
#include "client/modules/visuals/fullbright.hpp"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cfloat>
#include "client/render/ttf_font.hpp"
#include "client/render/reference_font.hpp"
#include "client/render/responsive.hpp"
#include "client/ui/Menu/clickgui.hpp"
#include "client/ui/Menu/weaverAdapter.hpp"
#include "client/ui/hud/style.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/movement/screenwalk.hpp"
#include "client/modules/movement/freecam.hpp"

namespace client_gui::detail {
float loaded_dpi=1;
std::atomic<bool> rendered_ready{false};
bool load_fonts(ImGuiIO& io,float dpi) {
    io.FontDefault=nullptr;io.Fonts->Clear();
    weaver::ttf::begin();
    regular=weaver::ttf::add(io,weaver::ttf::kUiFont,17*dpi);
    esp_font=reference_font::load(io,14*dpi);
    if(!esp_font)esp_font=weaver::ttf::add(io,"segoeui",14*dpi);
    bold=regular;
    ImFontConfig noticeFont;noticeFont.SizePixels=13*dpi;noticeFont.PixelSnapH=true;
    hit_notification::font=weaver::ttf::add(io,"segoeui",noticeFont.SizePixels);
    if(!hit_notification::font)hit_notification::font=io.Fonts->AddFontDefault(&noticeFont);
    icons=weaver::ttf::add(io,"weaver_icons",16*dpi);
    weaver::clickgui::loadAssets(io,dpi);weaver::hud::style::loadAssets(io,dpi);
    weaver::ttf::addRequested(io);
    if(auto* hud_face=umbrella::hud_font(14*dpi))esp_font=hud_face;
    if(!regular)regular=io.Fonts->AddFontDefault();
    if(!esp_font)esp_font=regular;
    if(!bold)bold=regular;
    io.FontDefault=regular;io.Fonts->TexDesiredWidth=4096;
    if(!io.Fonts->Build())return false;
    weaver::ttf::bake(io);
    reference_font::bake(io);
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
    RECT client{};if(!GetClientRect(game_window,&client)||client.right<=0||client.bottom<=0)return false;
    io.DisplaySize=ImVec2(float(client.right),float(client.bottom));
    if(!load_fonts(io,responsive::scale_for(io.DisplaySize,ImGui_ImplWin32_GetDpiScaleForHwnd(game_window))))return false;
    weaver_ui::initialize();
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
    // Never enter a backend frame with missing per-context backend state.
    // A render context may be replaced while the host is creating its window.
    if(!ImGui::GetIO().BackendRendererUserData&&!ImGui_ImplOpenGL3_Init("#version 130"))return false;
    if(!ImGui::GetIO().BackendPlatformUserData&&!ImGui_ImplWin32_InitForOpenGL(game_window))return false;
    RECT client{};if(!GetClientRect(game_window,&client)||client.right<=0||client.bottom<=0)return false;
    ImGui::GetIO().DisplaySize=ImVec2(float(client.right),float(client.bottom));
    float dpi=responsive::scale_for(ImGui::GetIO().DisplaySize,ImGui_ImplWin32_GetDpiScaleForHwnd(game_window));
    if(std::abs(dpi-loaded_dpi)>.01f||weaver::ttf::dirty()||umbrella::fonts_dirty()){ImGui_ImplOpenGL3_DestroyFontsTexture();if(!load_fonts(ImGui::GetIO(),dpi))return false;}
    process_events();weaver_ui::before_frame();update_cursor();
    ImGui::SetCurrentContext(imgui_context);
    if(!ImGui::GetIO().BackendRendererUserData||!ImGui::GetIO().BackendPlatformUserData)return false;
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();begin_layers();island_blur::capture_before(draw_layer(Layer::Hud));umbrella::tick();
    render_menu(); // Keep rendering during the closing transition.
    weaver_ui::commit();
    screen_walk::update();render_overlay();
    return true;
}
void end_frame() {
    ImGui::Render();merge_layers(ImGui::GetDrawData());
    glPushAttrib(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    // Minecraft's compatibility state must not threshold antialiased glyph alpha.
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_COLOR_LOGIC_OP);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glPopAttrib();
    rendered_ready.store(true);
}
void shutdown() {
    if (!initialized.load() || game_context != wglGetCurrentContext()) return;
    freecam::enabled=false;freecam::reset();screen_walk::release();fullbright::shutdown();release_arrow_texture();particles::release();items::release();hands::shutdown();saturation::shutdown();ambience::shutdown();detach_input(); save_config();
    native_skins::shutdown();chams::shutdown();
    ImGui::SetCurrentContext(imgui_context);
    umbrella::release();client_gui::skeet_native::release();
    hit_notification::font=nullptr;hit_notification::notices.clear();
    release_layers();ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(imgui_context);
    weaver::ttf::release();weaver_ui::reset_capture();
    imgui_context=nullptr; initialized.store(false);rendered_ready.store(false);
}
bool ready() { return initialized.load()&&rendered_ready.load(); }
bool is_open() { return menu_open.load(); }
void set_open(bool value) { menu_open.store(value); }
}
