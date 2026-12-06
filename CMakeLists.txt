cmake_minimum_required(VERSION 3.16)
project(ZSDK LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ZSDK_ENABLE_DEBUG_OVERLAY "Enable in-game OpenGL ES Debug & RAM/VRAM Overlay" ON)
option(ZSDK_TRACK_APP_HEAP "Track heap allocations in ZSDK apps" OFF)
option(ZSDK_ENABLE_LOGGING "Enable ZSDK_LOG_INFO and ZSDK_LOG_WARN logging" ON)
option(ZSDK_BUILD_ZEEBO "Build for Zeebo / Qualcomm BREW 4.0.2" ON)
option(ZSDK_ENABLE_LUA_VM "Embed the Lua 5.4 scripting VM (zsdk::script::LuaVM)" ON)
option(ZSDK_BUILD_EXAMPLES "Build ZSDK sample applications" ON)
option(ZSDK_BUILD_LUA_BINDINGS "Build modular Lua C bindings" ON)
option(ZSDK_LUA_BYTECODE "Compile Lua app scripts to stripped .luac bytecode instead of copying .lua source" OFF)
option(ZSDK_ENABLE_TESTS "Enable C ABI self-verification tests and bindings parity check" ON)

set(BREW_SDK_ROOT "C:/Users/Esther/AppData/Local/Programs/brew-sdk" CACHE PATH "Path to BREW/Zeebo SDK")

set(ZSDK_SOURCES
    src/core/app.cpp
    src/debug/embedded_font.cpp
    src/debug/memory_tracker.cpp
    src/debug/logger.cpp
    src/debug/debug_overlay.cpp
    src/input/input.cpp
    src/input/virtual_keyboard.cpp
    src/graphics/texture.cpp
    src/graphics/mesh_buffer.cpp
    src/graphics/renderer.cpp
    src/graphics/renderer_lighting.cpp
    src/graphics/renderer_state.cpp
    src/graphics/renderer_2d_vbo.cpp
    src/graphics/sprite_batch.cpp
    src/graphics/frustum.cpp
    src/graphics/gl_extensions.cpp
    src/audio/audio_engine.cpp
    src/audio/pcm_mixer.cpp
    src/c/zsdk_c_log.cpp
    src/c/zsdk_c_core.cpp
    src/c/zsdk_c_memory.cpp
    src/c/zsdk_c_input.cpp
    src/c/zsdk_c_audio.cpp
    src/c/zsdk_c_graphics.cpp
    src/c/zsdk_c_fs.cpp
    src/c/zsdk_c_net.cpp
    src/c/zsdk_c_security.cpp
    src/c/zsdk_c_zeeboid.cpp
    src/fs/savegame.cpp
    src/fs/vfs.cpp
    src/zeeboid/sqlite_reader.cpp
    src/zeeboid/zeeboid_db.cpp
    src/zeeboid/baked_head.cpp
    src/zeeboid/ztx.cpp
    src/zeeboid/avatar_parts.cpp
    src/zeeboid/avatar_face.cpp
    src/debug/file_log.cpp
)

if(ZSDK_BUILD_ZEEBO)
    list(APPEND ZSDK_SOURCES
        src/platform/zeebo/zeebo_core.cpp
        src/platform/zeebo/zeebo_signal.cpp
        src/platform/zeebo/zeebo_system_info.cpp
        src/platform/zeebo/zeebo_thread.cpp
        src/platform/zeebo/zeebo_input.cpp
        src/platform/zeebo/zeebo_keyboard_mouse.cpp
        src/platform/zeebo/zeebo_gl_context.cpp
        src/platform/zeebo/zeebo_display2d.cpp
        src/platform/zeebo/zeebo_image_decoder.cpp
        src/platform/zeebo/zeebo_sprite2d.cpp
        src/platform/zeebo/zeebo_fs.cpp
        src/platform/zeebo/zeebo_storage.cpp
        src/platform/zeebo/zeebo_database.cpp
        src/platform/zeebo/zeebo_audio.cpp
        src/platform/zeebo/zeebo_unzip.cpp
        src/platform/zeebo/zeebo_socket.cpp
        src/platform/zeebo/zeebo_net_extra.cpp
        src/platform/zeebo/zeebo_crypto.cpp
        src/platform/zeebo/zeebo_security_extra.cpp
    )
else()
    list(APPEND ZSDK_SOURCES
        src/platform/windows/windows_backend.cpp
        src/platform/windows/windows_wiimote.cpp
    )
endif()

if(ZSDK_ENABLE_LUA_VM)
    list(APPEND ZSDK_SOURCES src/script/lua_vm.cpp)
    file(GLOB ZSDK_LUA_SOURCES CONFIGURE_DEPENDS third_party/lua/*.c)
    add_library(zsdk_lua_runtime STATIC ${ZSDK_LUA_SOURCES})
    target_include_directories(zsdk_lua_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua)
    # LUAI_MAXCCALLS: Zeebo gives apps only 32 KB of stack; default 200 nested C calls could overflow it.
    target_compile_definitions(zsdk_lua_runtime PUBLIC LUA_32BITS=1 LUA_USE_C89=1 LUAI_MAXCCALLS=48)
    if(NOT MSVC)
        target_compile_options(zsdk_lua_runtime PRIVATE -O2 -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -w)
        if(ZSDK_BUILD_ZEEBO)
            target_compile_options(zsdk_lua_runtime PRIVATE -mlong-calls)
        endif()
    endif()
    if(NOT ZSDK_BUILD_ZEEBO)
        add_executable(zsdk_luac tools/zsdk_luac.c)
        target_link_libraries(zsdk_luac PRIVATE zsdk_lua_runtime)
        set_target_properties(zsdk_luac PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
        )
    endif()
endif()

add_library(zsdk STATIC ${ZSDK_SOURCES})
target_compile_definitions(zsdk PUBLIC ZSDK_TRACK_APP_HEAP=$<BOOL:${ZSDK_TRACK_APP_HEAP}>)

if(WIN32 AND NOT ZSDK_BUILD_ZEEBO)
    # Wii Remote (windows_wiimote.cpp): HID e SetupAPI.
    target_link_libraries(zsdk PUBLIC hid setupapi)
endif()
if(ZSDK_ENABLE_LUA_VM)
    target_link_libraries(zsdk PUBLIC zsdk_lua_runtime)
endif()

target_include_directories(zsdk
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(ZSDK_BUILD_ZEEBO)
    target_compile_definitions(zsdk PUBLIC ZSDK_PLATFORM_ZEEBO=1 ZSDK_PLATFORM_WINDOWS=0)
    target_include_directories(zsdk PRIVATE
        "${BREW_SDK_ROOT}/platform_402/BREW 4.0.2 SP19/sdk/inc"
        "${BREW_SDK_ROOT}/platform_402/BREW 4.0.2 SP19/inc"
        "${BREW_SDK_ROOT}/ogles_ext/unpacked/sdk/inc"
        "${BREW_SDK_ROOT}/zeebo_msi_extracted/BREW402SP09 IHID Extension Folder/sdk/inc"
    )
else()
    target_compile_definitions(zsdk PUBLIC ZSDK_PLATFORM_ZEEBO=0 ZSDK_PLATFORM_WINDOWS=1)
endif()

if(ZSDK_ENABLE_DEBUG_OVERLAY)
    target_compile_definitions(zsdk PUBLIC ZSDK_ENABLE_DEBUG_OVERLAY=1)
else()
    target_compile_definitions(zsdk PUBLIC ZSDK_ENABLE_DEBUG_OVERLAY=0)
endif()

if(ZSDK_ENABLE_LOGGING)
    target_compile_definitions(zsdk PUBLIC ZSDK_ENABLE_LOGGING=1)
else()
    target_compile_definitions(zsdk PUBLIC ZSDK_ENABLE_LOGGING=0)
endif()

if(MSVC)
    target_compile_options(zsdk PRIVATE /W4 /GR- /EHs-c-)
else()
    target_compile_options(zsdk PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics>
        -Wall -Wextra -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections
    )
    if(ZSDK_BUILD_ZEEBO)
        target_compile_options(zsdk PRIVATE -mlong-calls)   # ARM-only flag; breaks MinGW/Clang Windows builds
    endif()
endif()

include(cmake/ZsdkBrew.cmake)

if(ZSDK_BUILD_LUA_BINDINGS)
    add_subdirectory(bindings/lua)
endif()

if(ZSDK_BUILD_EXAMPLES)
    zsdk_add_brew_app(01_spinning_cube
        SOURCES examples/01_spinning_cube/main.cpp
    )
    zsdk_add_c_app(02_c_spinning_cube
        SOURCES examples/02_c_spinning_cube/cube_c.c
        MIF_CLASS_ID 0x01099002
        MIF_APP_NAME "ZSDK_C_Cube"
    )
    zsdk_add_lua_app(03_lua_spinning_cube
        SCRIPT examples/03_lua_spinning_cube/main.lua
        MIF_CLASS_ID 0x01099003
        MIF_APP_NAME "ZSDK_Lua_Cube"
    )
    zsdk_add_rust_app(04_rust_spinning_cube
        MANIFEST examples/04_rust_spinning_cube/Cargo.toml
        LIB_NAME zsdk_rust_spinning_cube
        MIF_CLASS_ID 0x01099004
        MIF_APP_NAME "ZSDK_Rust_Cube"
    )
endif()

if(ZSDK_ENABLE_TESTS)
    enable_testing()

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_custom_target(zsdk_check_bindings ALL
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_bindings.py"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Verifying ZSDK C ABI & Lua bindings parity"
        )
        add_test(NAME zsdk_bindings_parity
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_bindings.py"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        )
    endif()

    if(NOT ZSDK_BUILD_ZEEBO AND ZSDK_ENABLE_DEBUG_OVERLAY)
        add_executable(zsdk_memory_test tests/memory_tracker_test.cpp)
        target_link_libraries(zsdk_memory_test PRIVATE zsdk opengl32 user32 gdi32 winmm)
        if(ZSDK_ENABLE_LUA_VM)
            target_compile_definitions(zsdk_memory_test PRIVATE ZSDK_ENABLE_LUA_VM=1)
        endif()
        zsdk_enable_tracked_cpp_heap(zsdk_memory_test)
        add_test(NAME zsdk_memory_tracker COMMAND zsdk_memory_test)
    endif()

    add_library(zsdk_c_abi_compile_test OBJECT tests/c_abi_smoke_test.c)
    set_target_properties(zsdk_c_abi_compile_test PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_include_directories(zsdk_c_abi_compile_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

    if(NOT CMAKE_CROSSCOMPILING)
        # SqliteReader has no platform dependencies: build it alone and run it on the host.
        add_executable(zsdk_sqlite_reader_test tests/sqlite_reader_test.cpp src/zeeboid/sqlite_reader.cpp)
        target_include_directories(zsdk_sqlite_reader_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
        add_test(NAME zsdk_sqlite_reader COMMAND zsdk_sqlite_reader_test)
    endif()
endif()
