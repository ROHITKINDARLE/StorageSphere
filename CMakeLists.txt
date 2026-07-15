cmake_minimum_required(VERSION 3.22)

project(
    StorageSphere
    VERSION 1.0.0
    DESCRIPTION "Enterprise Distributed File Storage System"
    LANGUAGES CXX
)

# ─────────────────────────────────────────────────────────────────────────────
# C++20 Standard
# ─────────────────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ─────────────────────────────────────────────────────────────────────────────
# Default build type
# ─────────────────────────────────────────────────────────────────────────────
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Compiler:   ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")

# ─────────────────────────────────────────────────────────────────────────────
# Warning flags (compiler-specific)
# ─────────────────────────────────────────────────────────────────────────────
add_library(ss_compile_options INTERFACE)

if(MSVC)
    target_compile_options(ss_compile_options INTERFACE
        /W4
        /permissive-
        /Zc:__cplusplus
        /wd4068  # suppress unknown-pragma warnings (cross-platform headers)
        $<$<CONFIG:Release>:/O2>
    )
    target_compile_definitions(ss_compile_options INTERFACE
        _CRT_SECURE_NO_WARNINGS
        NOMINMAX
    )
else()
    target_compile_options(ss_compile_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Wcast-align
        -Woverloaded-virtual
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Debug>:-g>
    )
endif()

# ─────────────────────────────────────────────────────────────────────────────
# Global include directories
# Public interfaces are under include/; concrete class headers under src/
# ─────────────────────────────────────────────────────────────────────────────
set(SS_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/include/third_party
)

# ─────────────────────────────────────────────────────────────────────────────
# OpenSSL (Portable Search via find_package)
# ─────────────────────────────────────────────────────────────────────────────
if(WIN32 AND NOT OPENSSL_ROOT_DIR)
    if(EXISTS "C:/mingw64/opt")
        set(OPENSSL_ROOT_DIR "C:/mingw64/opt")
    elseif(EXISTS "C:/msys64/mingw64")
        set(OPENSSL_ROOT_DIR "C:/msys64/mingw64")
    endif()
endif()

find_package(OpenSSL REQUIRED)

# ─────────────────────────────────────────────────────────────────────────────
# Subsystem static libraries
# (ordered leaf → root so that link dependencies are acyclic)
# ─────────────────────────────────────────────────────────────────────────────

# ── ss_common ──────────────────────────────────────────────────────────────
add_library(ss_common STATIC
    src/common/Types.cpp
)
target_include_directories(ss_common PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_common PUBLIC ss_compile_options)

# ── ss_logging ─────────────────────────────────────────────────────────────
add_library(ss_logging STATIC
    src/logging/ConsoleLogger.cpp
)
target_include_directories(ss_logging PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_logging PUBLIC ss_common)

# ── ss_utils ───────────────────────────────────────────────────────────────
add_library(ss_utils STATIC
    src/utils/UUIDGenerator.cpp
    src/utils/ChecksumService.cpp
    src/utils/BenchmarkService.cpp
)
target_include_directories(ss_utils PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_utils PUBLIC ss_logging
    OpenSSL::Crypto
)

# ── ss_security ────────────────────────────────────────────────────────────
add_library(ss_security STATIC
    src/security/AESEncryption.cpp
    src/security/ZLibCompression.cpp
)
target_include_directories(ss_security PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_security PUBLIC ss_logging)

# ── ss_config ──────────────────────────────────────────────────────────────
add_library(ss_config STATIC
    src/config/ConfigManager.cpp
)
target_include_directories(ss_config PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_config PUBLIC ss_logging)

# ── ss_metadata ────────────────────────────────────────────────────────────
add_library(ss_metadata STATIC
    src/metadata/FileMetadataImpl.cpp
    src/metadata/BlockMetadataImpl.cpp
    src/metadata/MetadataRepository.cpp
)
target_include_directories(ss_metadata PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_metadata PUBLIC ss_utils ss_logging ss_common)

# ── ss_storage ─────────────────────────────────────────────────────────────
# Forward-declare ss_core before ss_storage to resolve circular header need
add_library(ss_core STATIC
    src/core/StorageNode.cpp
    src/core/MasterNode.cpp
    src/core/NodeRegistry.cpp
)
target_include_directories(ss_core PUBLIC ${SS_INCLUDE_DIRS})

add_library(ss_storage STATIC
    src/storage/ChunkManager.cpp
    src/storage/StorageEngine.cpp
)
target_include_directories(ss_storage PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_storage PUBLIC ss_metadata ss_security ss_utils ss_logging ss_common)

# ── ss_core (deps resolved now that ss_storage is declared) ────────────────
target_link_libraries(ss_core PUBLIC ss_storage ss_metadata ss_logging ss_common)

# ── ss_network ─────────────────────────────────────────────────────────────
add_library(ss_network STATIC
    src/network/ClusterCoordinator.cpp
)
target_include_directories(ss_network PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_network PUBLIC ss_core ss_logging ss_common)

# ── ss_events ──────────────────────────────────────────────────────────────
# Phase 1: interfaces only (IEvent, IEventBus, EventType enum).
# Phase 2+: InProcessEventBus, AsyncEventBus implementations added here.
add_library(ss_events STATIC
    src/events/EventBusPlaceholder.cpp
)
target_include_directories(ss_events PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_events PUBLIC ss_common)

# ── ss_cli ─────────────────────────────────────────────────────────────────
add_library(ss_cli STATIC
    src/cli/CLIHandler.cpp
)
target_include_directories(ss_cli PUBLIC ${SS_INCLUDE_DIRS})
target_link_libraries(ss_cli PUBLIC ss_storage ss_config ss_logging ss_common)

# ─────────────────────────────────────────────────────────────────────────────
# Main executable
# ─────────────────────────────────────────────────────────────────────────────
add_executable(StorageSphere main.cpp)
target_include_directories(StorageSphere PRIVATE ${SS_INCLUDE_DIRS})
target_link_libraries(StorageSphere PRIVATE
    ss_cli
    ss_events
    ss_network
    ss_core
    ss_storage
    ss_metadata
    ss_security
    ss_utils
    ss_config
    ss_logging
    ss_common
)

# ─────────────────────────────────────────────────────────────────────────────
# Tests (placeholder — GTest integration in Phase 2)
# ─────────────────────────────────────────────────────────────────────────────
option(SS_BUILD_TESTS "Build test suite" OFF)
if(SS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ─────────────────────────────────────────────────────────────────────────────
# Install rules (optional — for packaging in future phases)
# ─────────────────────────────────────────────────────────────────────────────
install(TARGETS StorageSphere DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)
install(FILES configs/storagesphere.conf DESTINATION etc/storagesphere)
