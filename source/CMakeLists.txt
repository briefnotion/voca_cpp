cmake_minimum_required(VERSION 3.16)
project(voca_cpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO REQUIRED IMPORTED_TARGET portaudio-2.0)

# whisper.cpp: offline speech-to-text engine (ggml-quantized Whisper models).
# Vendored via FetchContent so there's nothing to check in - only the build
# step needs network access. Runtime stays fully offline either way.
#
# GPU (CUDA) build: this machine has an NVIDIA GTX 1070 (compute capability
# 6.1) sitting unused - GGML_CUDA=ON builds ggml's CUDA backend so whisper
# runs on it instead of CPU. Falls back to CPU automatically at runtime if no
# CUDA device is found (see whisper_context_params::use_gpu in voca.cpp),
# so this is safe to leave on even on a machine without an NVIDIA GPU -
# it just costs extra build time.
include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(GGML_CUDA ON CACHE BOOL "" FORCE)
set(CMAKE_CUDA_ARCHITECTURES "61" CACHE STRING "" FORCE)
FetchContent_Declare(
    whisper_cpp
    GIT_REPOSITORY https://github.com/ggml-org/whisper.cpp.git
    GIT_TAG v1.9.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(whisper_cpp)

# Strict warnings-as-errors, matching olli's CMakeLists.txt (and lira_cpp's).
function(apply_strict_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(${target} PRIVATE
                -Weverything
                -Werror
                -Wno-volatile
            )
        else()
            target_compile_options(${target} PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Wshadow
                -Wnon-virtual-dtor
                -Wold-style-cast
                -Wcast-align
                -Wunused
                -Woverloaded-virtual
                -Wconversion
                -Wsign-conversion
                -Wmisleading-indentation
                -Werror
                -Wno-volatile
            )
        endif()
    endif()
endfunction()

add_library(voca voca.cpp)
target_link_libraries(voca PUBLIC Threads::Threads whisper PkgConfig::PORTAUDIO)
# SYSTEM so whisper.cpp/ggml's own headers (which trip -Wshadow etc. under our
# strict flags) aren't warned on - only voca.cpp's own code is held to that bar.
target_include_directories(voca SYSTEM PRIVATE
    ${whisper_cpp_SOURCE_DIR}/include
    ${whisper_cpp_SOURCE_DIR}/ggml/include
)
apply_strict_warnings(voca)

add_executable(voca_demo main.cpp)
target_link_libraries(voca_demo PRIVATE voca)
apply_strict_warnings(voca_demo)
