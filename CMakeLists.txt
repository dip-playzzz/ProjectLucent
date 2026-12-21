cmake_minimum_required(VERSION 3.22)
project(Lucent VERSION 1.0.0 LANGUAGES CXX)

if(NOT ANDROID OR NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Use Android NDK r28c, arm64-v8a")
endif()

set(PRELOADER_ANDROID_ROOT
    "${CMAKE_CURRENT_SOURCE_DIR}/preloader-android"
    CACHE PATH "Preloader Android source directory")

if(NOT EXISTS "${PRELOADER_ANDROID_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Preloader Android source not found")
endif()

add_subdirectory(
    "${PRELOADER_ANDROID_ROOT}"
    "${CMAKE_BINARY_DIR}/preloader-android"
)

add_library(lucent SHARED src/mod.cpp)

set_target_properties(lucent PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_VISIBILITY_PRESET hidden
)

target_include_directories(lucent PRIVATE
    src
    "${PRELOADER_ANDROID_ROOT}/include"
)

target_compile_options(lucent PRIVATE
    -Wall -Wextra -Werror -fexceptions
)

target_link_options(lucent PRIVATE
    -Wl,--no-undefined
    -Wl,-z,max-page-size=16384
)

target_link_libraries(lucent PRIVATE
    preloader
    EGL
    GLESv3
    log
    dl
)
