cmake_minimum_required(VERSION 3.28)

option(WAKESIM_CUDA "build the cuda backend" ON)
option(WAKESIM_TESTS "build the test executables" ON)

# static crt everywhere
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CUDA_RUNTIME_LIBRARY Static)

if(WAKESIM_CUDA)
    # native code per architecture, ptx for newer
    if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
        set(CMAKE_CUDA_ARCHITECTURES 75-real 80-real 86-real 87-real 88-real 89-real 90-real 100-real 103-real 107-real 110-real 120-real 121-real 121-virtual)
    endif()
    project(wakesim LANGUAGES C CXX CUDA)
    find_package(CUDAToolkit REQUIRED)
    if(CUDAToolkit_VERSION_MAJOR LESS 13)
        message(FATAL_ERROR "wakesim needs cuda 13.x, found ${CUDAToolkit_VERSION}")
    endif()
else()
    project(wakesim LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CUDA_STANDARD 20)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(Dependencies)
include(Embed)

# non-release = dev build
set(WAKESIM_DEV_DEFINE $<$<NOT:$<CONFIG:Release>>:WAKESIM_DEV=1>)

function(wakesim_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8 /Zc:__cplusplus>)
    endif()
    target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endfunction()

add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_subdirectory(src)

if(WAKESIM_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
