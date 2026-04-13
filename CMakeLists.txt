cmake_minimum_required(VERSION 3.20)
project(ASRPipeline CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Warnings
# MSVC uses different warning flags than GCC/Clang
if(MSVC)
    add_compile_options(
        /W4         # high warning level
        /wd4100     # suppress: unreferenced formal parameter
        /wd4505     # suppress: unreferenced local function
        /wd4996     # suppress: deprecated functions
        /wd4244     # suppress: conversion possible loss of data
        /wd4267     # suppress: size_t to int conversion
    )
else()
    # Linux / macOS (keep your WSL build working too)
    add_compile_options(-Wall -Wextra -Wno-unused-function)
endif()

# ══════════════════════════════════════════════════════
# WHISPER.CPP
# ══════════════════════════════════════════════════════

set(WHISPER_DIR
    "${CMAKE_SOURCE_DIR}/model/whisper.cpp"
    CACHE PATH "Path to whisper.cpp directory"
)

message(STATUS "Looking for whisper.cpp at: ${WHISPER_DIR}")

if(NOT EXISTS "${WHISPER_DIR}")
    message(FATAL_ERROR
        "whisper.cpp not found: ${WHISPER_DIR}\n"
        "Make sure the path is correct."
    )
endif()

# ── Find whisper and ggml libraries
# Windows: .lib files are import libraries for the .dll
# Linux:   .so files are the shared libraries directly
if(WIN32)
    # On your machine:
    # whisper.lib  → build\src\Release\
    # ggml*.lib    → build\ggml\src\Release\
    find_library(WHISPER_LIB
        NAMES whisper
        HINTS
            "${WHISPER_DIR}/build/src/Release"
            "${WHISPER_DIR}/build/src/Debug"
            "${WHISPER_DIR}/build/src"
            "${WHISPER_DIR}/build/bin/Release"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_LIB
        NAMES ggml
        HINTS
            "${WHISPER_DIR}/build/ggml/src/Release"
            "${WHISPER_DIR}/build/ggml/src/Debug"
            "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_BASE_LIB
        NAMES ggml-base
        HINTS
            "${WHISPER_DIR}/build/ggml/src/Release"
            "${WHISPER_DIR}/build/ggml/src/Debug"
            "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_CPU_LIB
        NAMES ggml-cpu
        HINTS
            "${WHISPER_DIR}/build/ggml/src/Release"
            "${WHISPER_DIR}/build/ggml/src/Debug"
            "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

else()
    # Linux / macOS — .so files
    find_library(WHISPER_LIB
        NAMES whisper
        HINTS "${WHISPER_DIR}/build/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_LIB
        NAMES ggml
        HINTS "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_BASE_LIB
        NAMES ggml-base
        HINTS "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )

    find_library(GGML_CPU_LIB
        NAMES ggml-cpu
        HINTS "${WHISPER_DIR}/build/ggml/src"
        NO_DEFAULT_PATH
        REQUIRED
    )
endif()

message(STATUS "whisper  : ${WHISPER_LIB}")
message(STATUS "ggml     : ${GGML_LIB}")
message(STATUS "ggml-base: ${GGML_BASE_LIB}")
message(STATUS "ggml-cpu : ${GGML_CPU_LIB}")

# ══════════════════════════════════════════════════════
# PORTAUDIO
# ══════════════════════════════════════════════════════

if(WIN32)
    # Tell CMake where vcpkg installed portaudio
    # This is more reliable than relying on toolchain file alone
    set(CMAKE_PREFIX_PATH
        "C:/vcpkg/installed/x64-windows"
        ${CMAKE_PREFIX_PATH}
    )
    # vcpkg provides portaudio as a CMake package
    # Requires: -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
    find_package(portaudio CONFIG REQUIRED)
    set(PORTAUDIO_TARGET portaudio)
else()
    # Linux: use pkg-config
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)
    set(PORTAUDIO_TARGET ${PORTAUDIO_LIBRARIES})
endif()

# ══════════════════════════════════════════════════════
# EXECUTABLE
# ══════════════════════════════════════════════════════

add_executable(asr_pipeline
    src/main.cpp
    src/config.hpp
    src/model.hpp
    src/vad.hpp
    src/extractor.hpp
    src/decoder.hpp
    src/pipeline.hpp
    src/capture.hpp
)

# ── Include directories
target_include_directories(asr_pipeline PRIVATE
    src/
    ${WHISPER_DIR}/include
    ${WHISPER_DIR}/ggml/include
)

if(NOT WIN32)
    # Linux only — portaudio headers via pkg-config
    target_include_directories(asr_pipeline PRIVATE
        ${PORTAUDIO_INCLUDE_DIRS}
    )
endif()

# ── Link libraries
target_link_libraries(asr_pipeline PRIVATE
    ${WHISPER_LIB}
    ${GGML_LIB}
    ${GGML_BASE_LIB}
    ${GGML_CPU_LIB}
    ${PORTAUDIO_TARGET}
)

if(WIN32)
    target_link_libraries(asr_pipeline PRIVATE
        winmm       # Windows audio
        ole32       # COM
    )
else()
    target_link_libraries(asr_pipeline PRIVATE
        pthread     # std::thread, std::mutex
        dl          # dynamic linker
        m           # math: log(), sqrt()
    )
endif()

# ══════════════════════════════════════════════════════
# WINDOWS: COPY DLLs NEXT TO THE .EXE AFTER BUILD
# Without this step the .exe cannot find whisper.dll
# at runtime and crashes immediately
# ══════════════════════════════════════════════════════

if(WIN32)
    # DLLs on your machine are in build\bin\Release\
    set(WHISPER_DLL_DIR "${WHISPER_DIR}/build/bin/Release")

    add_custom_command(TARGET asr_pipeline POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${WHISPER_DLL_DIR}/whisper.dll"
            "${WHISPER_DLL_DIR}/ggml.dll"
            "${WHISPER_DLL_DIR}/ggml-base.dll"
            "${WHISPER_DLL_DIR}/ggml-cpu.dll"
            $<TARGET_FILE_DIR:asr_pipeline>
        COMMENT "Copying whisper DLLs to output directory"
    )

    # Also copy portaudio DLL from vcpkg
    add_custom_command(TARGET asr_pipeline POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "C:/vcpkg/installed/x64-windows/bin/portaudio.dll"
            $<TARGET_FILE_DIR:asr_pipeline>
        COMMENT "Copying portaudio.dll to output directory"
    )
endif()

# ══════════════════════════════════════════════════════
# LINUX: RPATH so the binary finds .so files at runtime
# ══════════════════════════════════════════════════════

if(NOT WIN32)
    set_target_properties(asr_pipeline PROPERTIES
        BUILD_RPATH
            "${WHISPER_DIR}/build/src:${WHISPER_DIR}/build/ggml/src"
        INSTALL_RPATH
            "${WHISPER_DIR}/build/src:${WHISPER_DIR}/build/ggml/src"
    )
endif()


# ══════════════════════════════════════════════════════
# BUILD SUMMARY
# ══════════════════════════════════════════════════════

message(STATUS "")
message(STATUS "══════════════════════════════════════════")
message(STATUS "  ASR Pipeline — Build Configuration")
message(STATUS "══════════════════════════════════════════")
message(STATUS "  Platform    : ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Compiler    : ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "  Project     : ${CMAKE_SOURCE_DIR}")
message(STATUS "  whisper.cpp : ${WHISPER_DIR}")
message(STATUS "  whisper lib : ${WHISPER_LIB}")
message(STATUS "  ggml        : ${GGML_LIB}")
message(STATUS "  ggml-base   : ${GGML_BASE_LIB}")
message(STATUS "  ggml-cpu    : ${GGML_CPU_LIB}")
message(STATUS "══════════════════════════════════════════")
message(STATUS "")

# add models directory
add_custom_command(TARGET asr_pipeline POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:asr_pipeline>/models
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/models/ggml-small.bin $<TARGET_FILE_DIR:asr_pipeline>/models/
)