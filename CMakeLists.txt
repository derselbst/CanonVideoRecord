cmake_minimum_required(VERSION 3.16)

project(CanonVideoRecord
    VERSION 1.0.0
    DESCRIPTION "Auto-retriggering movie recorder for Canon EOS cameras using the Canon EDSDK"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32)
    message(FATAL_ERROR
        "The Canon EDSDK shipped in this workspace only provides Windows binaries. "
        "Configure and build this project on Windows (MSVC recommended).")
endif()

# --- Locate the Canon EDSDK that ships inside the workspace -------------------
set(EDSDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/EDSDKv131201W/Windows")

# The C headers are shared between the 32-bit and 64-bit distributions.
set(EDSDK_INCLUDE_DIR "${EDSDK_ROOT}/EDSDK/Header")

# Pick the import library / DLLs that match the target architecture.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(EDSDK_ARCH_DIR "${EDSDK_ROOT}/EDSDK_64")
else()
    set(EDSDK_ARCH_DIR "${EDSDK_ROOT}/EDSDK")
endif()

set(EDSDK_IMPORT_LIB "${EDSDK_ARCH_DIR}/Library/EDSDK.lib")
set(EDSDK_DLL_DIR "${EDSDK_ARCH_DIR}/Dll")

if(NOT EXISTS "${EDSDK_INCLUDE_DIR}/EDSDK.h")
    message(FATAL_ERROR "Could not find EDSDK.h under ${EDSDK_INCLUDE_DIR}.")
endif()
if(NOT EXISTS "${EDSDK_IMPORT_LIB}")
    message(FATAL_ERROR "Could not find EDSDK.lib at ${EDSDK_IMPORT_LIB}.")
endif()

# --- Application target -------------------------------------------------------
add_executable(CanonVideoRecord
    src/main.cpp
    src/CameraController.cpp)

target_include_directories(CanonVideoRecord PRIVATE
    "${EDSDK_INCLUDE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_link_libraries(CanonVideoRecord PRIVATE "${EDSDK_IMPORT_LIB}")

target_compile_definitions(CanonVideoRecord PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE)

if(MSVC)
    target_compile_options(CanonVideoRecord PRIVATE /W4 /permissive-)
endif()

# --- Copy the required EDSDK runtime DLLs next to the executable --------------
# The Canon documentation requires every DLL from the DLL folder to live in the
# same directory as the client application.
add_custom_command(TARGET CanonVideoRecord POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${EDSDK_DLL_DIR}/EDSDK.dll"
        "${EDSDK_DLL_DIR}/EdsImage.dll"
        "$<TARGET_FILE_DIR:CanonVideoRecord>"
    COMMENT "Copying Canon EDSDK runtime DLLs next to CanonVideoRecord")
