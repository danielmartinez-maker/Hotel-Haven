cmake_minimum_required(VERSION 3.25)
project(HotelHaven VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
enable_testing()
find_package(Python3 COMPONENTS Interpreter QUIET)
add_subdirectory(Tools/ContentPipeline)
add_subdirectory(optimization)
add_subdirectory(game)

add_library(hh_soundtrack_catalog STATIC game/audio/SoundtrackCatalog.cpp)
target_include_directories(hh_soundtrack_catalog PUBLIC game/audio)
target_compile_features(hh_soundtrack_catalog PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(hh_soundtrack_catalog PRIVATE /W4 /permissive-)
else()
    target_compile_options(hh_soundtrack_catalog PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_executable(hh_soundtrack_catalog_tests game/audio/SoundtrackCatalogTests.cpp)
target_link_libraries(hh_soundtrack_catalog_tests PRIVATE hh_soundtrack_catalog)
add_test(NAME hh_soundtrack_catalog_tests COMMAND hh_soundtrack_catalog_tests)
set(HH_SOUNDTRACK_ASSET_NAMES
    Morning_in_the_Atrium.mp3
    Sunlight_on_Marble.mp3
    The_Concierge_Desk.mp3
    First_Light_on_Marble.mp3)
set(HH_SOUNDTRACK_ASSETS_PRESENT TRUE)
foreach(HH_SOUNDTRACK_ASSET IN LISTS HH_SOUNDTRACK_ASSET_NAMES)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/game/data/audio/${HH_SOUNDTRACK_ASSET}")
        set(HH_SOUNDTRACK_ASSETS_PRESENT FALSE)
    endif()
endforeach()
if(HH_SOUNDTRACK_ASSETS_PRESENT)
    add_test(
        NAME hh_soundtrack_assets
        COMMAND ${CMAKE_COMMAND}
                -DHH_SOUNDTRACK_DIR=${CMAKE_CURRENT_SOURCE_DIR}/game/data/audio
                -P ${CMAKE_CURRENT_SOURCE_DIR}/game/audio/VerifySoundtrackAssets.cmake)
else()
    message(WARNING "Hotel Haven soundtrack MP3 files are absent; playback will remain disabled until they are placed in game/data/audio")
endif()

add_executable(hotel_haven_headless game/app/HeadlessMain.cpp)
target_link_libraries(hotel_haven_headless PRIVATE hh_game)
add_test(NAME hh_campaign COMMAND hotel_haven_headless --days 14 --restock)
add_test(
    NAME hh_balance_summary_cli
    COMMAND hotel_haven_headless --days 14 --seed 20260909
            --run-id ci-balance
            --balance-summary ${CMAKE_BINARY_DIR}/balance-runs/ci-balance.json)
add_test(
    NAME hh_balance_output_alias_cli
    COMMAND hotel_haven_headless --days 0 --seed 20260909
            --run-id ci-balance-alias
            --balance-output ${CMAKE_BINARY_DIR}/balance-runs/ci-balance-alias.json)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME hh_balance_summary_semantics
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/Tools/BalanceLab/validate_headless_summary.py
                ${CMAKE_BINARY_DIR}/balance-runs/ci-balance.json
                --expected-run-id ci-balance
                --min-guest-satisfaction 20)
    set_tests_properties(hh_balance_summary_semantics PROPERTIES DEPENDS hh_balance_summary_cli)
    add_test(
        NAME hh_balance_summary_frontier
        COMMAND ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/Tools/BalanceLab/balance_lab.py
                frontier
                --input-dir ${CMAKE_BINARY_DIR}/balance-runs
                --output-dir ${CMAKE_BINARY_DIR}/balance-output)
    set_tests_properties(hh_balance_summary_frontier PROPERTIES DEPENDS hh_balance_summary_semantics)
endif()
install(TARGETS hotel_haven_headless RUNTIME DESTINATION .)
add_library(hh_world_view STATIC game/app/WorldView.cpp game/app/WorldAssetBindings.cpp)
target_include_directories(hh_world_view PUBLIC game/app renderer/include)
target_link_libraries(hh_world_view PUBLIC hh_game)
add_executable(hh_world_view_tests game/app/WorldViewTests.cpp)
target_link_libraries(hh_world_view_tests PRIVATE hh_world_view)
add_test(NAME hh_world_view_tests COMMAND hh_world_view_tests)

add_library(hh_build_tools STATIC game/app/BuildToolCommands.cpp)
target_include_directories(hh_build_tools PUBLIC game/app frontend/include)
target_link_libraries(hh_build_tools PUBLIC hh_game)
add_executable(hh_build_tool_tests game/app/BuildToolTests.cpp)
target_link_libraries(hh_build_tool_tests PRIVATE hh_build_tools hh_world_view)
add_test(NAME hh_build_tool_tests COMMAND hh_build_tool_tests)

add_executable(hh_final07_client_contract_tests game/app/InGameUiContractTests.cpp)
target_include_directories(hh_final07_client_contract_tests PRIVATE game/app frontend/include)
add_test(NAME hh_final07_client_contract_tests COMMAND hh_final07_client_contract_tests)

if(WIN32)
    add_subdirectory(renderer)
    add_subdirectory(frontend)

    # Compile the Win32 FINAL-07 shell independently from hh_game so UI
    # regressions remain visible even when an unrelated simulation target fails.
    add_library(hh_final07_ui_compile OBJECT
        game/app/GameMain.cpp
        game/app/ClientUi.cpp
        game/app/Final07Panels.cpp
        game/app/UiDraw.cpp)
    target_compile_definitions(hh_final07_ui_compile PRIVATE
        NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    target_compile_features(hh_final07_ui_compile PRIVATE cxx_std_20)
    target_include_directories(hh_final07_ui_compile PRIVATE
        game/app
        game/include
        frontend/include
        renderer/include
        renderer/src
        Tools/ContentPipeline/include
        optimization/include)
    if(MSVC)
        target_compile_options(hh_final07_ui_compile PRIVATE
            /W4 /permissive- /utf-8)
    endif()

    add_library(hh_runtime_world_assets STATIC game/app/RuntimeWorldAssets.cpp)
    target_include_directories(hh_runtime_world_assets PUBLIC game/app renderer/include)
    target_link_libraries(hh_runtime_world_assets PUBLIC hh_world_view hh_renderer_core)
    add_executable(hh_runtime_world_assets_tests game/app/RuntimeWorldAssetsTests.cpp)
    target_include_directories(hh_runtime_world_assets_tests PRIVATE game/app renderer/include)
    target_link_libraries(hh_runtime_world_assets_tests PRIVATE hh_runtime_world_assets hh_asset_format)
    add_test(NAME hh_runtime_world_assets_tests COMMAND hh_runtime_world_assets_tests)

    add_library(hh_frame_pipeline STATIC game/app/FramePipeline.cpp)
    target_include_directories(hh_frame_pipeline PUBLIC game/app renderer/include)
    target_link_libraries(hh_frame_pipeline PUBLIC hh_renderer_core)
    add_executable(hh_frame_pipeline_tests game/app/FramePipelineTests.cpp)
    target_include_directories(hh_frame_pipeline_tests PRIVATE game/app renderer/include)
    target_link_libraries(hh_frame_pipeline_tests PRIVATE hh_frame_pipeline)
    add_test(NAME hh_frame_pipeline_tests COMMAND hh_frame_pipeline_tests)

    add_library(hh_game_ui_bridge STATIC
        game/app/GameUiBridge.cpp
        game/app/GameUiEconomyBridge.cpp
        game/app/GameUiCommandRouter.cpp
        game/app/Final06UiCommandAdapter.cpp)
    target_include_directories(hh_game_ui_bridge PUBLIC game/app)
    target_link_libraries(hh_game_ui_bridge PUBLIC hh_game hh_frontend_core)
    add_executable(hh_game_ui_bridge_tests game/app/GameUiBridgeTests.cpp)
    target_link_libraries(hh_game_ui_bridge_tests PRIVATE hh_game_ui_bridge hh_build_tools)
    add_test(NAME hh_game_ui_bridge_tests COMMAND hh_game_ui_bridge_tests)
    add_executable(hh_game_ui_command_router_tests game/app/GameUiCommandRouterTests.cpp)
    target_link_libraries(hh_game_ui_command_router_tests PRIVATE hh_game_ui_bridge)
    add_test(NAME hh_game_ui_command_router_tests COMMAND hh_game_ui_command_router_tests)
    add_executable(hh_game_ui_economy_integration_tests game/app/GameUiEconomyIntegrationTests.cpp)
    target_link_libraries(hh_game_ui_economy_integration_tests PRIVATE hh_game_ui_bridge)
    add_test(NAME hh_game_ui_economy_integration_tests COMMAND hh_game_ui_economy_integration_tests)

    add_executable(hotel_haven WIN32
        game/app/GameMain.cpp
        game/app/ClientUi.cpp
        game/app/Final07Panels.cpp
        game/app/UiDraw.cpp)
    target_compile_definitions(hotel_haven PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    target_link_libraries(hotel_haven PRIVATE
        hh_game
        hh_build_tools
        hh_world_view
        hh_runtime_world_assets
        hh_frame_pipeline
        hh_game_ui_bridge
        hh_frontend_core
        hh_renderer_core
        hh_renderer_d3d11
        user32
        gdi32
        gdiplus
        shell32
        xinput9_1_0)
    target_include_directories(hotel_haven PRIVATE game/app)
    if(MSVC)
        target_compile_options(hotel_haven PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_custom_command(TARGET hotel_haven POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:hotel_haven>/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/InstancedBox.hlsl" "$<TARGET_FILE_DIR:hotel_haven>/shaders/InstancedBox.hlsl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/Mesh.hlsl" "$<TARGET_FILE_DIR:hotel_haven>/shaders/Mesh.hlsl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/Lighting.hlsli" "$<TARGET_FILE_DIR:hotel_haven>/shaders/Lighting.hlsli"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/game/data" "$<TARGET_FILE_DIR:hotel_haven>/data")

    add_custom_target(hotel_haven_stage_runtime_assets
        COMMAND ${CMAKE_COMMAND}
            "-DHH_COOKED_ASSET_ROOT=${CMAKE_CURRENT_SOURCE_DIR}/Build/CookedAssets"
            "-DHH_RUNTIME_ASSET_ROOT=$<TARGET_FILE_DIR:hotel_haven>/data/assets"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageRuntimeAssets.cmake"
        DEPENDS hotel_haven
        COMMENT "Staging 745 renderer-safe cooked Hotel Haven assets")

    install(TARGETS hotel_haven RUNTIME DESTINATION .)
    install(FILES renderer/shaders/InstancedBox.hlsl renderer/shaders/Mesh.hlsl renderer/shaders/Lighting.hlsli DESTINATION shaders)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Build/CookedAssets/"
        DESTINATION data/assets
        FILES_MATCHING PATTERN "*.hasset")
endif()
install(DIRECTORY game/data/ DESTINATION data)
install(FILES README.md docs/IMPLEMENTATION_STATUS.md DESTINATION .)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_FILE_NAME "Hotel-Haven-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}")
include(CPack)
