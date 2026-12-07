cmake_minimum_required(VERSION 3.24)
project(QuestHud LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(HUD_BUILD_TESTS "Build unit tests" ON)

include(cmake/Dependencies.cmake)

# --- hud_core: pure logic, no graphics or XR. Everything here is unit-testable.
add_library(hud_core STATIC
  src/core/geo.cpp
  src/core/math.cpp
  src/core/command.cpp
  src/core/radial.cpp
  src/core/safety_governor.cpp
  src/core/image.cpp
  src/hud/follow_placement.cpp
  src/hud/quad_projection.cpp
  src/hud/compass_tape.cpp
  src/hud/elevation_tape.cpp
  src/nav/manual_source.cpp
  src/nav/web_mercator.cpp
  src/nav/tile_store.cpp
  src/nav/route.cpp
  src/nav/route_providers.cpp
  src/nav/navigator.cpp
  src/nav/google_tiles.cpp
  src/nav/phone_source.cpp
  src/nav/fused_source.cpp
  src/nav/mgrs.cpp
  src/nav/geo_frame.cpp
  src/net/http_util.cpp
  src/spot/spot.cpp
  src/spot/spot_store.cpp
  src/spot/triangulate.cpp
  src/spot/spotter.cpp
  src/spot/spot_commands.cpp
  src/tak/cot.cpp
  src/tak/tak_mesh.cpp
  src/tak/team.cpp
  src/tak/team_commands.cpp
  src/radar/radar_frame.cpp
  src/vision/gray_image.cpp
  src/vision/target_extent.cpp
  src/vision/camera_source.cpp
  src/vision/image_file_camera.cpp
  src/radar/radar_source.cpp
  src/radar/radar_scene.cpp
  src/radar/radar_commands.cpp
  src/drone/drone_telemetry.cpp
  src/drone/drone_camera.cpp
  src/drone/drone_link.cpp
  src/drone/drone_spotter.cpp
  src/drone/drone_commands.cpp
)
target_include_directories(hud_core PUBLIC src)
target_include_directories(hud_core SYSTEM PRIVATE ${stb_SOURCE_DIR})
target_link_libraries(hud_core PUBLIC nlohmann_json::nlohmann_json pugixml::pugixml)
target_compile_options(hud_core PRIVATE -Wall -Wextra)

# --- hud_radio: Mumble voice (TLS, Opus, audio devices).
add_library(hud_radio STATIC
  src/radio/protobuf_wire.cpp
  src/radio/mumble_protocol.cpp
  src/radio/mumble_client.cpp
  src/radio/radio.cpp
  src/radio/radio_commands.cpp
)
add_library(hud_miniaudio STATIC src/radio/miniaudio_impl.cpp)
target_include_directories(hud_miniaudio SYSTEM PUBLIC ${miniaudio_SOURCE_DIR})
if(APPLE)
  target_link_libraries(hud_miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
endif()
target_link_libraries(hud_radio PUBLIC hud_core PRIVATE opus OpenSSL::SSL OpenSSL::Crypto hud_miniaudio)
target_compile_options(hud_radio PRIVATE -Wall -Wextra)

# --- hud_net: HTTPS via libcurl, kept apart so pure logic never needs it.
add_library(hud_net STATIC src/net/http.cpp)
target_link_libraries(hud_net PUBLIC hud_core CURL::libcurl)
target_compile_options(hud_net PRIVATE -Wall -Wextra)

# --- hud_ui: drawing and app management on top of ImGui, no XR.
add_library(hud_ui STATIC
  src/apps/app_host.cpp
  src/app/command_router.cpp
  src/hud/app_selector.cpp
  src/hud/hud_canvas.cpp
  src/hud/panel_chrome.cpp
  src/hud/spot_symbol.cpp
  src/hud/spot_overlay.cpp
  src/hud/radar_overlay.cpp
  src/hud/drone_overlay.cpp
  src/hud/team_overlay.cpp
)
target_link_libraries(hud_ui PUBLIC hud_core hud_radio imgui)
target_compile_options(hud_ui PRIVATE -Wall -Wextra)

# --- hud_modules: self-registering widgets and apps. OBJECT library so the
# linker never drops a module whose only reference is its registration.
# New widget or app: add its .cpp here, nothing else.
add_library(hud_modules OBJECT
  src/hud/widgets/compass_widget.cpp
  src/hud/widgets/elevation_widget.cpp
  src/hud/widgets/clock_widget.cpp
  src/hud/widgets/status_widget.cpp
  src/hud/widgets/guidance_widget.cpp
  src/hud/widgets/radio_widget.cpp
  src/apps/map_app.cpp
  src/apps/spots_app.cpp
  src/apps/radar_app.cpp
  src/apps/drone_app.cpp
  src/apps/team_app.cpp
  src/apps/radio_app.cpp
  src/apps/vision_app.cpp
  src/apps/assistant_app.cpp
  src/apps/notes_app.cpp
  src/apps/system_app.cpp
)
target_link_libraries(hud_modules PUBLIC hud_ui)
target_compile_options(hud_modules PRIVATE -Wall -Wextra)

# --- hud_engine: OpenXR session, Vulkan, quad layers, ImGui surfaces.
add_library(hud_engine STATIC
  src/xr/vulkan_context.cpp
  src/xr/xr_runtime.cpp
  src/xr/xr_input.cpp
  src/xr/passthrough.cpp
  src/xr/quad_layer.cpp
  src/render/imgui_surface.cpp
  src/render/texture_cache.cpp
  src/app/hud_application.cpp
)
target_link_libraries(hud_engine PUBLIC hud_ui openxr_loader Vulkan::Vulkan)
target_compile_definitions(hud_engine PUBLIC XR_USE_GRAPHICS_API_VULKAN)
target_compile_options(hud_engine PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

# --- Desktop executable (macOS / Linux) for Meta XR Simulator.
add_executable(quest_hud_desktop
  src/main_desktop.cpp
  src/platform/desktop/desktop_system_status.cpp
  $<TARGET_OBJECTS:hud_modules>
)
target_link_libraries(quest_hud_desktop PRIVATE hud_engine hud_net)
target_compile_definitions(quest_hud_desktop PRIVATE
  HUD_ASSET_DIR="${CMAKE_CURRENT_BINARY_DIR}/assets")

file(COPY ${imgui_SOURCE_DIR}/misc/fonts/Cousine-Regular.ttf
     DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/assets)

# Test peer for the radio: a second Mumble user that can send a tone.
add_executable(mumble_probe tools/mumble_probe.cpp)
target_link_libraries(mumble_probe PRIVATE hud_radio)

if(HUD_BUILD_TESTS)
  enable_testing()
  add_executable(hud_tests
    tests/test_main.cpp
    tests/test_geo.cpp
    tests/test_follow_placement.cpp
    tests/test_compass_tape.cpp
    tests/test_elevation_tape.cpp
    tests/test_manual_source.cpp
    tests/test_safety_governor.cpp
    tests/test_radial.cpp
    tests/test_command.cpp
    tests/test_app_host.cpp
    tests/test_command_router.cpp
    tests/test_web_mercator.cpp
    tests/test_tile_store.cpp
    tests/test_route.cpp
    tests/test_navigator.cpp
    tests/test_phone_source.cpp
    tests/test_mgrs.cpp
    tests/test_spot.cpp
    tests/test_cot.cpp
    tests/test_quad_projection.cpp
    tests/test_radar.cpp
    tests/test_stadia.cpp
    tests/test_drone.cpp
    tests/test_team.cpp
    tests/test_radio.cpp
  )
  target_link_libraries(hud_tests PRIVATE hud_ui doctest::doctest)
  target_include_directories(hud_tests SYSTEM PRIVATE ${stb_SOURCE_DIR})
  add_test(NAME hud_tests COMMAND hud_tests)
endif()
