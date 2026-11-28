cmake_minimum_required(VERSION 3.21)
project(weaver VERSION 0.3 LANGUAGES C CXX RC)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_definitions(UNICODE _UNICODE)
if(MSVC)
  add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>")
  # Keep /showIncludes in one language so Ninja tracks changed headers.
  set(CMAKE_CL_SHOWINCLUDES_PREFIX "Note: including file: ")
  # Optional helper: only enable it when the packaged Python really exists.
  set(WEAVER_MSVC_OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/tools/build/msvc_output.py")
  set(WEAVER_RUNTIME_PYTHON "${CMAKE_CURRENT_SOURCE_DIR}/tools/autodumper/runtime/python.exe")
  if(EXISTS "${WEAVER_MSVC_OUTPUT}" AND EXISTS "${WEAVER_RUNTIME_PYTHON}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${WEAVER_RUNTIME_PYTHON};${WEAVER_MSVC_OUTPUT}")
    set(CMAKE_C_COMPILER_LAUNCHER "${CMAKE_CXX_COMPILER_LAUNCHER}")
  endif()
endif()
include_directories(src/weaver src extern extern/imgui)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
set(GUI_SOURCES
  src/weaver/client/ui/Menu/clickgui.cpp
  src/weaver/client/ui/Menu/widgets.cpp
  src/weaver/client/render/ttf_font.cpp
  src/weaver/client/render/assets.cpp
  src/weaver/util/color/themeUtil.cpp
  src/weaver/api/managers/modules/moduleManager.cpp
  src/weaver/api/managers/binds/bindManager.cpp
  src/weaver/api/events/eventUtil.cpp
  src/client/ui/Menu/weaverAdapter.cpp
  src/client/ui/Menu/guiState.cpp
  src/client/ui/Menu/menuAdapter.cpp
  src/client/render/renderer.cpp
  src/client/render/layers.cpp
  src/client/ui/Menu/umbrella/menu.cpp
  src/client/ui/Menu/umbrella/font_data.cpp
  src/client/ui/Menu/umbrella/island_blur.cpp
  src/client/modules/visuals/fullbright.cpp
  src/client/modules/visuals/player_esp.cpp
  src/client/modules/visuals/item_icons.cpp
  src/client/modules/visuals/particles.cpp
  src/client/modules/misc/fastloot.cpp
  src/client/modules/visuals/saturation.cpp
  src/client/modules/visuals/ambience.cpp
  src/client/modules/combat/aimbot.cpp
  src/client/modules/combat/hit_feedback.cpp
  src/client/modules/movement/screenwalk.cpp
  src/client/modules/combat/prediction.cpp
  src/client/modules/visuals/arrows.cpp
  src/client/modules/display/arraylist.cpp
  src/client/modules/display/hud.cpp
  src/client/modules/visuals/zoom.cpp
  src/client/modules/visuals/hands.cpp
  src/client/modules/visuals/chams.cpp
  src/client/modules/visuals/native_skins.cpp
  src/weaver/client/ui/hud/style.cpp
  src/weaver/client/ui/hud/impl/watermark.cpp
  src/weaver/client/ui/hud/impl/keybinds.cpp
  src/weaver/client/ui/hud/impl/targethud.cpp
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
  src/client/game/silent_runtime.cpp
  src/client/hooks/hooks.cpp
)
add_library(skeet_ui STATIC
  extern/skeet_ui/src/gui.cpp
  extern/skeet_ui/src/gui_layout.cpp
  extern/skeet_ui/src/scrollbar.cpp
  extern/skeet_ui/src/textbox.cpp
  extern/skeet_ui/src/widgets.cpp
  extern/skeet_ui/src/combobox.cpp
  extern/skeet_ui/src/button.cpp
  extern/skeet_ui/src/menu_tree.cpp
  extern/skeet_ui/src/menu_render.cpp
  extern/skeet_ui/src/render_queue.cpp
  extern/skeet_ui/src/font_cache.cpp
  extern/skeet_ui/src/font_metrics.cpp
  extern/skeet_ui/src/text_metrics.cpp
  extern/skeet_ui/src/menu/window_render.cpp
  extern/skeet_ui/src/menu/window_input.cpp
  extern/skeet_ui/src/menu/window_events.cpp
  src/client/ui/Menu/skeet_native.cpp
)
target_compile_features(skeet_ui PRIVATE cxx_std_20)
target_include_directories(skeet_ui PRIVATE extern/skeet_ui/include)
target_link_libraries(skeet_ui PUBLIC opengl32 user32)
add_library(client_gui STATIC ${GUI_SOURCES})
target_link_libraries(client_gui PUBLIC skeet_ui)
target_link_libraries(client_gui PUBLIC opengl32 gdi32 user32 dwmapi imm32 dwrite windowscodecs ole32 iphlpapi ws2_32 winmm)
add_library(minhook STATIC
  extern/minhook/src/buffer.c
  extern/minhook/src/hook.c
  extern/minhook/src/trampoline.c
  extern/minhook/src/hde/hde64.c
)
add_library(weaver SHARED src/dllmain.cpp ${ENGINE_SOURCES})
option(WEAVER_SILENT_TRACE_ONLY "Record shot angles without changing packets" OFF)
if(WEAVER_SILENT_TRACE_ONLY)
  target_compile_definitions(weaver PRIVATE WEAVER_SILENT_TRACE_ONLY=1)
endif()
target_link_libraries(weaver PRIVATE client_gui minhook)
if(MSVC)
  target_link_options(weaver PRIVATE "/MAP:${CMAKE_CURRENT_BINARY_DIR}/weaver.map")
endif()
add_executable(Loader tools/loader/main.cpp)
add_executable(ReadProbe tools/autodumper/read_probe.cpp ${ENGINE_SOURCES})
target_compile_definitions(ReadProbe PRIVATE WEAVER_LIVE_READ_TEST=1)
target_link_libraries(ReadProbe PRIVATE client_gui minhook)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/render_test.cpp")
add_executable(RenderTest tests/render_test.cpp ${ENGINE_SOURCES})
target_compile_definitions(RenderTest PRIVATE WEAVER_LIVE_READ_TEST=1)
target_link_libraries(RenderTest PRIVATE client_gui minhook)
endif()
add_executable(GuiPreview tools/preview/main.cpp)
foreach(skin_target weaver GuiPreview ReadProbe)
  target_sources(${skin_target} PRIVATE src/client/modules/visuals/skin_bundle.rc)
  target_include_directories(${skin_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()
target_link_libraries(GuiPreview PRIVATE client_gui)
set(WEAVER_RUNTIME_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin/FreeCum" CACHE PATH "Runtime output directory")
set(RUNTIME_TARGETS weaver Loader GuiPreview ReadProbe)
if(TARGET RenderTest)
  list(APPEND RUNTIME_TARGETS RenderTest)
endif()
foreach(target ${RUNTIME_TARGETS})
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${WEAVER_RUNTIME_DIRECTORY}/$<CONFIG>"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin/$<CONFIG>")
endforeach()
enable_testing()
if(MSVC)
  enable_language(ASM_MASM)
  add_executable(SilentEntryTest tests/silent_entry_test.cpp tests/silent_entry_test.asm)
  add_test(NAME SilentInterpreterRegisterPreservation COMMAND SilentEntryTest)
  file(GLOB WEAVER_LOCAL_JDK_INCLUDES "$ENV{USERPROFILE}/.jdks/*/include")
  find_path(WEAVER_JNI_INCLUDE jni.h HINTS "$ENV{JAVA_HOME}/include" ${WEAVER_LOCAL_JDK_INCLUDES})
  if(WEAVER_JNI_INCLUDE)
    get_filename_component(WEAVER_TEST_JDK "${WEAVER_JNI_INCLUDE}" DIRECTORY)
    if(EXISTS "${WEAVER_TEST_JDK}/bin/javac.exe")
      add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/silent-fixture/SilentFixture.class"
        COMMAND "${WEAVER_TEST_JDK}/bin/javac.exe" -d "${CMAKE_CURRENT_BINARY_DIR}/silent-fixture" "${CMAKE_CURRENT_SOURCE_DIR}/tests/SilentFixture.java"
        DEPENDS tests/SilentFixture.java VERBATIM)
      add_custom_target(SilentJavaFixture DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/silent-fixture/SilentFixture.class")
      add_executable(SilentJvmTest tests/silent_jvm_test.cpp)
      target_include_directories(SilentJvmTest PRIVATE "${WEAVER_JNI_INCLUDE}" "${WEAVER_JNI_INCLUDE}/win32")
      add_dependencies(SilentJvmTest SilentJavaFixture)
      add_test(NAME SilentJavaSerializationAndGC COMMAND SilentJvmTest "${WEAVER_TEST_JDK}/bin/server/jvm.dll" "${CMAKE_CURRENT_BINARY_DIR}/silent-fixture")
    endif()
  endif()
endif()
add_executable(HitSoundTest tests/hitsound_test.cpp)
target_link_libraries(HitSoundTest PRIVATE client_gui)
add_test(NAME HitSoundOverlap COMMAND HitSoundTest)
add_executable(RecoilCurveTest tests/recoil_curve_test.cpp)
add_test(NAME RecoilKeyframeRestoration COMMAND RecoilCurveTest)
add_executable(LootPolicyTest tests/loot_policy_test.cpp)
add_test(NAME ArmorAndShootPolicy COMMAND LootPolicyTest)
add_executable(LootRuntimeTest tests/loot_runtime_test.cpp src/client/modules/misc/fastloot.cpp)
target_link_libraries(LootRuntimeTest PRIVATE minhook user32)
add_test(NAME InventoryCallbacksAndRetries COMMAND LootRuntimeTest)
add_executable(ProbePolicyTest tests/probe_policy_test.cpp)
add_test(NAME StartupProbePolicy COMMAND ProbePolicyTest)
add_executable(PredictionTest tests/prediction_test.cpp src/client/modules/combat/prediction.cpp)
add_test(NAME ProjectileInterception COMMAND PredictionTest)
if(TARGET RenderTest)
  add_test(NAME Renderer COMMAND RenderTest)
endif()
add_test(NAME ClickGui COMMAND GuiPreview --verify)
add_test(NAME AimSelectionAndZoom COMMAND GuiPreview --aim-quality)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/silent_test.cpp")
add_executable(SilentTest tests/silent_test.cpp)
add_test(NAME SilentMathAndPacketImage COMMAND SilentTest)
endif()
