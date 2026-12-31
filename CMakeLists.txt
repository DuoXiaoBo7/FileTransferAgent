# FileTransferAgent - native ISO C++23 console application
# Builds with the compiler/CMake toolchain shipped by Qt 6.8.3,
# without linking, including, or using any Qt library, module, or API.
cmake_minimum_required(VERSION 3.30)
project(FileTransferAgent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(FileTransferAgent
    src/main.cpp
)

target_include_directories(FileTransferAgent PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(FileTransferAgent PRIVATE
    CPPHTTPLIB_THREAD_POOL_COUNT=8
)

if(WIN32)
    # cpp-httplib uses Winsock2; MinGW does not honor MSVC's #pragma comment(lib, ...).
    # shell32/ole32 are required for SHGetKnownFolderPath / CoTaskMemFree (Desktop lookup).
    target_link_libraries(FileTransferAgent PRIVATE ws2_32 shell32 ole32 wtsapi32 userenv)
    enable_language(RC)
    target_sources(FileTransferAgent PRIVATE src/app.rc)
    # Lets windres resolve the icon referenced by src/app.rc.
    target_include_directories(FileTransferAgent PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/static")
endif()

if(MSVC)
    target_compile_options(FileTransferAgent PRIVATE /W4)
else()
    target_compile_options(FileTransferAgent PRIVATE -Wall -Wextra)
endif()

set_target_properties(FileTransferAgent PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_CURRENT_SOURCE_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_CURRENT_SOURCE_DIR}/bin"
)
