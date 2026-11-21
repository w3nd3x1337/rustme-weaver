cmake_minimum_required(VERSION 3.21)
project(weaver VERSION 0.3 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE)
if(MSVC)
  add_compile_options(/utf-8)
endif()
include_directories(src/lunaris src extern extern/imgui)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
set(GUI_SOURCES
  src/lunaris/client/ui/Menu/clickgui.cpp
  src/lunaris/client/ui/Menu/widgets.cpp
  src/lunaris/client/render/ttf_font.cpp
  src/lunaris/client/render/assets.cpp
  src/lunaris/util/color/themeUtil.cpp
  src/lunaris/api/managers/modules/moduleManager.cpp
  src/lunaris/api/managers/binds/bindManager.cpp
  src/lunaris/api/events/eventUtil.cpp
  src/client/ui/Menu/lunarisAdapter.cpp
  src/client/ui/Menu/guiState.cpp
  src/client/ui/Menu/menuAdapter.cpp
  src/client/render/renderer.cpp
  src/client/render/layers.cpp
  src/client/modules/visuals/fullbright.cpp
  src/client/modules/visuals/player_esp.cpp
  src/client/modules/combat/aimbot.cpp
  src/client/modules/movement/screenwalk.cpp
  src/client/modules/combat/prediction.cpp
  src/client/modules/visuals/arrows.cpp
  src/client/modules/display/arraylist.cpp
  src/client/modules/display/hud.cpp
  src/client/modules/misc/fastloot.cpp
  src/client/modules/visuals/ambience.cpp
  src/client/modules/visuals/particles.cpp
  src/client/modules/visuals/saturation.cpp
  src/client/modules/visuals/zoom.cpp
  src/client/modules/visuals/item_icons.cpp
  src/client/modules/visuals/hands.cpp
  src/lunaris/client/ui/hud/style.cpp
  src/lunaris/client/ui/hud/impl/watermark.cpp
  src/lunaris/client/ui/hud/impl/keybinds.cpp
  src/lunaris/client/ui/hud/impl/targethud.cpp
  src/api/managers/binds/win32Input.cpp
  src/api/managers/config/configManager.cpp
  src/api/managers/modules/weaverRegistry.cpp
  extern/imgui/imgui.cpp
  extern/imgui/imgui_draw.cpp
  extern/imgui/imgui_tables.cpp
  extern/imgui/imgui_widgets.cpp
  extern/imgui/backends/imgui_impl_win32.cpp
  extern/imgui/backends/imgui_impl_opengl3.cpp
)
set(ENGINE_SOURCES
  src/client/client.cpp
  src/client/game/game.cpp
  src/client/game/latency.cpp
  src/client/hooks/hooks.cpp
)
add_library(client_gui STATIC ${GUI_SOURCES})
target_link_libraries(client_gui PUBLIC opengl32 gdi32 user32 dwmapi imm32 dwrite windowscodecs ole32 iphlpapi ws2_32)
add_library(minhook STATIC
  extern/minhook/src/buffer.c
  extern/minhook/src/hook.c
  extern/minhook/src/trampoline.c
  extern/minhook/src/hde/hde64.c
)
add_library(weaver SHARED src/dllmain.cpp ${ENGINE_SOURCES})
target_link_libraries(weaver PRIVATE client_gui minhook)
add_executable(Loader tools/loader/main.cpp)
add_executable(RenderTest tests/render_test.cpp tests/item_esp_test.cpp ${ENGINE_SOURCES})
target_link_libraries(RenderTest PRIVATE client_gui minhook)
add_executable(GuiPreview tools/preview/main.cpp)
target_link_libraries(GuiPreview PRIVATE client_gui)
foreach(target weaver Loader RenderTest GuiPreview)
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin/PressModules20261121/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin/$<CONFIG>")
endforeach()
enable_testing()
add_test(NAME Renderer COMMAND RenderTest)
add_test(NAME ClickGui COMMAND GuiPreview --verify)
