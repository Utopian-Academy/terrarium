cmake_minimum_required(VERSION 3.16)
# C is required by the DPF plugin framework (plugin/dpf).
project(Terrarium VERSION 0.70.05 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TERRARIUM_USE_FLUIDSYNTH "Enable FluidSynth-backed synth output" OFF)
option(TERRARIUM_BUILD_PLUGIN "Build the CLAP/VST3/LV2 plugin (requires plugin/dpf checkout)" ON)

configure_file(
  src/terrarium_version.hpp.in
  ${CMAKE_CURRENT_BINARY_DIR}/generated/terrarium_version.hpp
  @ONLY
)

if(WIN32)
  # vcpkg / MSVC: pkg-config resolves the debug SDL2 lib even in Release;
  # use SDL2's CMake config package instead.
  find_package(SDL2 CONFIG REQUIRED)
  set(SDL2_LIBRARIES $<IF:$<TARGET_EXISTS:SDL2::SDL2>,SDL2::SDL2,SDL2::SDL2-static>)
  set(SDL2_INCLUDE_DIRS "")
  set(SDL2_CFLAGS_OTHER "")
else()
  find_package(PkgConfig REQUIRED)
  # The imported target carries the library folder too, which Homebrew needs.
  pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
  set(SDL2_LIBRARIES PkgConfig::SDL2)
endif()

add_executable(terrarium
  src/main.cpp
  src/terrarium_core.cpp
  src/terrarium_audio.cpp
  src/terrarium_app.cpp
  src/terrarium_glyphs.cpp
  src/terrarium_midi_names.cpp
  src/terrarium_visuals.cpp
  src/terrarium_ui.cpp
  src/terrarium_render.cpp
  src/terrarium_runtime.cpp
  src/terrarium_patch.cpp
)

target_include_directories(terrarium PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}/generated
  ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(terrarium PRIVATE
  ${SDL2_LIBRARIES}
)

target_compile_options(terrarium PRIVATE
  ${SDL2_CFLAGS_OTHER}
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# Real MIDI output (ALSA sequencer port) so Terrarium can play external
# synths/VST hosts. Optional: without it the MidiOut stub is compiled.
if(NOT WIN32)
  pkg_check_modules(ALSA alsa)
endif()
if(ALSA_FOUND)
  target_compile_definitions(terrarium PRIVATE TERRARIUM_HAS_ALSA)
  target_include_directories(terrarium PRIVATE ${ALSA_INCLUDE_DIRS})
  target_link_libraries(terrarium PRIVATE ${ALSA_LIBRARIES})
endif()

# Minimal 200x200-pixel build for very low-power hardware (Raspberry Pi Zero):
# one pixel per world cell into a streaming texture, redrawn only on sim ticks.
add_executable(terrarium-pico
  src/terrarium_pico.cpp
  src/terrarium_core.cpp
)
# World size for the pico build (one pixel per cell — match your panel;
# e.g. 136 for a 136px round LED disc).
set(TERRA_PICO_SIZE 200 CACHE STRING "pico world size in cells/pixels")
target_compile_definitions(terrarium-pico PRIVATE
  TERRA_W=${TERRA_PICO_SIZE} TERRA_H=${TERRA_PICO_SIZE} SDL_MAIN_HANDLED TERRARIUM_PICO_FRAME_INPUTS=1)
target_include_directories(terrarium-pico PRIVATE ${SDL2_INCLUDE_DIRS})
target_link_libraries(terrarium-pico PRIVATE ${SDL2_LIBRARIES})
target_compile_options(terrarium-pico PRIVATE
  ${SDL2_CFLAGS_OTHER}
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# Double-clicking either app on Windows should open its world, not a console.
if(MSVC)
  foreach(app terrarium terrarium-pico)
    target_link_options(${app} PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  endforeach()
endif()

# Headless contact sheet: renders the pixelview palette to a BMP with no
# window and no panel. Colour work cannot be judged by reading arithmetic.
add_executable(terrarium-contact
  tools/terrarium_contact.cpp
  src/terrarium_core.cpp
)
set(TERRA_CONTACT_SIZE 200 CACHE STRING "contact-sheet world size in cells")
target_compile_definitions(terrarium-contact PRIVATE
  TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE} SDL_MAIN_HANDLED)
target_include_directories(terrarium-contact PRIVATE src)
target_compile_options(terrarium-contact PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# Mod-matrix / musical-identity check, headless.
add_executable(terrarium-modcheck
  tools/terrarium_modcheck.cpp
  src/terrarium_core.cpp
)
target_compile_definitions(terrarium-modcheck PRIVATE
  TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE} SDL_MAIN_HANDLED)
target_include_directories(terrarium-modcheck PRIVATE src)

# Native wind reversal/clock wrap and full-frame continuity regression.
add_executable(terrarium-visual-motion-check
  tools/terrarium_visual_motion_check.cpp src/terrarium_core.cpp)
target_compile_definitions(terrarium-visual-motion-check PRIVATE
  TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE})
target_include_directories(terrarium-visual-motion-check PRIVATE src)
include(CTest)
if(BUILD_TESTING)
  add_executable(terrarium-pico-pacing-check tools/terrarium_pico_pacing_check.cpp)
  target_include_directories(terrarium-pico-pacing-check PRIVATE src)
  add_test(NAME terrarium-pico-pacing-check COMMAND terrarium-pico-pacing-check)
  foreach(size 140 200)
    add_executable(terrarium-pico-frame-inputs-${size}
      tools/terrarium_pico_frame_inputs_check.cpp src/terrarium_core.cpp)
    target_compile_definitions(terrarium-pico-frame-inputs-${size} PRIVATE
      TERRA_W=${size} TERRA_H=${size} TERRARIUM_PICO_FRAME_INPUTS=1
      TERRARIUM_PICO_FRAME_INPUTS_PROBE=1)
    target_include_directories(terrarium-pico-frame-inputs-${size} PRIVATE src)
    add_test(NAME terrarium-pico-frame-inputs-${size}
      COMMAND terrarium-pico-frame-inputs-${size})
  endforeach()
  add_test(NAME terrarium-visual-motion-check COMMAND terrarium-visual-motion-check)
  foreach(size 140 200)
    add_executable(terrarium-sky-drift-${size}
      tools/terrarium_sky_drift_check.cpp src/terrarium_core.cpp)
    target_compile_definitions(terrarium-sky-drift-${size} PRIVATE TERRA_W=${size} TERRA_H=${size})
    target_include_directories(terrarium-sky-drift-${size} PRIVATE src)
    add_test(NAME terrarium-sky-drift-${size} COMMAND terrarium-sky-drift-${size})
  endforeach()
  # Fixed 200-cell shelf fixture: use identical size across contact/panel
  # build configurations so a rare crest transition cannot lose coverage.
  add_executable(terrarium-foam-continuity-check
    tools/terrarium_foam_continuity_check.cpp src/terrarium_core.cpp)
  target_compile_definitions(terrarium-foam-continuity-check PRIVATE TERRA_W=200 TERRA_H=200)
  target_include_directories(terrarium-foam-continuity-check PRIVATE src)
  add_test(NAME terrarium-foam-continuity-check
    COMMAND terrarium-foam-continuity-check 2.0 992 --verify)
endif()

# Real desktop glyph color and shared pixel calendar regression.
add_executable(terrarium-elegance-check tools/terrarium_elegance_check.cpp
  src/terrarium_core.cpp src/terrarium_visuals.cpp src/terrarium_glyphs.cpp)
target_compile_definitions(terrarium-elegance-check PRIVATE
  TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE} SDL_MAIN_HANDLED)
target_include_directories(terrarium-elegance-check PRIVATE src ${SDL2_INCLUDE_DIRS})
target_link_libraries(terrarium-elegance-check PRIVATE ${SDL2_LIBRARIES})
target_compile_options(terrarium-elegance-check PRIVATE ${SDL2_CFLAGS_OTHER})
if(BUILD_TESTING)
  add_test(NAME terrarium-elegance-check COMMAND terrarium-elegance-check)
endif()

# Shared patch/music and plugin frame bridge regression (no SDL or DAW).
find_package(Threads REQUIRED)
add_executable(terrarium-patch-check
  tools/terrarium_patch_check.cpp src/terrarium_core.cpp
  src/terrarium_patch.cpp src/terrarium_audio.cpp)
add_executable(terrarium-midi-schedule-check
  tools/terrarium_midi_schedule_check.cpp src/terrarium_core.cpp src/terrarium_audio.cpp)
add_executable(terrarium-view-bridge-check tools/terrarium_view_bridge_check.cpp)
add_executable(terrarium-parameter-state-check tools/terrarium_parameter_state_check.cpp)
target_include_directories(terrarium-parameter-state-check PRIVATE plugin)
target_link_libraries(terrarium-parameter-state-check PRIVATE Threads::Threads)
add_executable(terrarium-editor-routing-check tools/terrarium_editor_routing_check.cpp src/terrarium_core.cpp)
target_include_directories(terrarium-editor-routing-check PRIVATE plugin src)
target_compile_definitions(terrarium-editor-routing-check PRIVATE TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE})
target_link_libraries(terrarium-editor-routing-check PRIVATE Threads::Threads)
foreach(t terrarium-patch-check terrarium-midi-schedule-check terrarium-view-bridge-check)
  target_compile_definitions(${t} PRIVATE TERRA_W=${TERRA_CONTACT_SIZE} TERRA_H=${TERRA_CONTACT_SIZE})
  target_include_directories(${t} PRIVATE src plugin)
endforeach()
target_link_libraries(terrarium-view-bridge-check PRIVATE Threads::Threads)
if(BUILD_TESTING)
  add_test(NAME terrarium-patch-check COMMAND terrarium-patch-check)
  add_test(NAME terrarium-midi-schedule-check COMMAND terrarium-midi-schedule-check)
  add_test(NAME terrarium-view-bridge-check COMMAND terrarium-view-bridge-check)
  add_test(NAME terrarium-parameter-state-check COMMAND terrarium-parameter-state-check)
  add_test(NAME terrarium-editor-routing-check COMMAND terrarium-editor-routing-check)
endif()

if(TERRARIUM_USE_FLUIDSYNTH)
  pkg_check_modules(FLUIDSYNTH REQUIRED fluidsynth)
  target_compile_definitions(terrarium PRIVATE USE_FLUIDSYNTH)
  target_include_directories(terrarium PRIVATE
    ${FLUIDSYNTH_INCLUDE_DIRS}
  )
  target_link_libraries(terrarium PRIVATE
    ${FLUIDSYNTH_LIBRARIES}
  )
  target_compile_options(terrarium PRIVATE
    ${FLUIDSYNTH_CFLAGS_OTHER}
  )

  # FluidSynth's pipewire audio driver requires pw_init() before use.
  pkg_check_modules(PIPEWIRE libpipewire-0.3)
  if(PIPEWIRE_FOUND)
    target_compile_definitions(terrarium PRIVATE TERRARIUM_HAS_PIPEWIRE)
    # SYSTEM: PipeWire headers use C compound literals that trip -Wpedantic.
    target_include_directories(terrarium SYSTEM PRIVATE ${PIPEWIRE_INCLUDE_DIRS})
    target_link_libraries(terrarium PRIVATE ${PIPEWIRE_LIBRARIES})
    target_compile_options(terrarium PRIVATE ${PIPEWIRE_CFLAGS_OTHER})
  endif()
endif()

# ---- Plugin build (CLAP / VST3 / LV2 MIDI generator via DPF) ----
# The plugin reuses the SDL-free sim core + engine and emits the same
# notes/CCs into the host instead of an ALSA port. It shares the standalone's
# patch file (~/.config/terrarium/patch.txt).
if(TERRARIUM_BUILD_PLUGIN)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugin/dpf/CMakeLists.txt)
    # Never build a plugin that can restore a project's settings wrongly.
    foreach(format CLAP VST3)
      file(READ plugin/dpf/distrho/src/DistrhoPlugin${format}.cpp dpf_source)
      string(FIND "${dpf_source}" "if (i == read)" dpf_fixed)
      if(dpf_fixed EQUAL -1)
        message(FATAL_ERROR "plugin/dpf lacks Terrarium's saved-settings fix. Run "
          "tools/prepare_dpf.sh, or: git -C plugin/dpf apply ../patches/dpf-state-short-reads.patch")
      endif()
    endforeach()
    add_subdirectory(plugin/dpf)
    dpf_add_plugin(terrarium-vat
      TARGETS clap vst3 lv2
      FILES_DSP
        plugin/TerrariumPlugin.cpp
        src/terrarium_core.cpp
        src/terrarium_audio.cpp
        src/terrarium_patch.cpp
      FILES_UI
        plugin/TerrariumUI.cpp
    )
    target_include_directories(terrarium-vat PUBLIC plugin src)
    # DPF's common UI archive is the legacy fallback. CLAP compiles its
    # own createUI() before the fallback archive; the exact DSP pointer
    # feature is selected only for this format's wrapper and editor source.
    target_sources(terrarium-vat-clap PRIVATE plugin/TerrariumUI.cpp)
    target_compile_definitions(terrarium-vat-clap PRIVATE TERRARIUM_DIRECT_EDITOR=1)
    if(BUILD_TESTING)
      add_executable(terrarium-plugin-editor-check tools/terrarium_plugin_editor_check.cpp
        plugin/dpf/distrho/DistrhoPluginMain.cpp)
      target_compile_definitions(terrarium-plugin-editor-check PRIVATE DISTRHO_PLUGIN_TARGET_STATIC)
      target_link_libraries(terrarium-plugin-editor-check PRIVATE terrarium-vat-dsp)
      add_test(NAME terrarium-plugin-editor-check COMMAND terrarium-plugin-editor-check)
      add_executable(terrarium-plugin-render-parity-check
        tools/terrarium_plugin_render_parity_check.cpp
        plugin/dpf/distrho/DistrhoPluginMain.cpp)
      target_compile_definitions(terrarium-plugin-render-parity-check PRIVATE DISTRHO_PLUGIN_TARGET_STATIC)
      target_link_libraries(terrarium-plugin-render-parity-check PRIVATE terrarium-vat-dsp)
      add_test(NAME terrarium-plugin-render-parity-check COMMAND terrarium-plugin-render-parity-check)
      # Save and restore the settings of the finished CLAP and VST3 modules,
      # including a project saved by Installer Preview 1.
      add_executable(terrarium-state-roundtrip-check tools/terrarium_state_roundtrip_check.cpp)
      target_include_directories(terrarium-state-roundtrip-check PRIVATE plugin/dpf/distrho/src)
      target_link_libraries(terrarium-state-roundtrip-check PRIVATE ${CMAKE_DL_LIBS})
      foreach(format clap vst3)
        add_test(NAME terrarium-${format}-state COMMAND terrarium-state-roundtrip-check
          ${format} $<TARGET_FILE:terrarium-vat-${format}>)
        add_test(NAME terrarium-${format}-state-preview1 COMMAND terrarium-state-roundtrip-check
          ${format} $<TARGET_FILE:terrarium-vat-${format}>
          --read-state ${CMAKE_CURRENT_SOURCE_DIR}/tools/fixtures/preview1-${format}.state)
      endforeach()
    endif()
  else()
    message(WARNING "TERRARIUM_BUILD_PLUGIN is ON but plugin/dpf is missing; "
                    "fetch it with tools/prepare_dpf.sh")
  endif()
endif()
