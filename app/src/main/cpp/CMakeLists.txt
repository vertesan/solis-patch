cmake_minimum_required(VERSION 3.31.5)
project(${MOD_NAME} VERSION ${MOD_VERSION})

find_package(xdl REQUIRED CONFIG)
find_package(shadowhook REQUIRED CONFIG)

add_library(${MOD_NAME} SHARED
    runtime/bootstrap.cpp
    runtime/frame_update.cpp
    runtime/jni_bridge.cpp
    runtime/il2cpp.cpp
    runtime/settings.cpp
    features/camera/camera.cpp
    features/camera/dressing_room.cpp
    features/network/certificates.cpp
    features/network/endpoints.cpp
    features/graphics/graphics.cpp
    features/motion/physics.cpp
    features/motion/skin_scale.cpp
    features/live/portrait_live.cpp
    features/live/preview_reveal.cpp
    features/live/panorama_overlay.cpp
    features/diagnostics/diagnostics.cpp)
target_compile_features(${MOD_NAME} PRIVATE cxx_std_23)
target_include_directories(${MOD_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} includes)
target_compile_definitions(${MOD_NAME} PRIVATE SOLIS_LOG_TAG="${MOD_LOG_TAG}")
target_compile_options(${MOD_NAME} PRIVATE -Werror=format -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections)
target_link_options(${MOD_NAME} PRIVATE -Wl,-z,max-page-size=16384 -Wl,--gc-sections -Wl,--hash-style=both)
target_link_libraries(${MOD_NAME} PRIVATE log android xdl::xdl shadowhook::shadowhook)
