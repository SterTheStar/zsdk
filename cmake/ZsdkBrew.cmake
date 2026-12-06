# ==============================================================================
# ZsdkBrew.cmake - Helper for building Qualcomm BREW / Zeebo .mod + .mif apps
# ==============================================================================
#
# Usage:
#   include(cmake/ZsdkBrew.cmake)
#   zsdk_add_brew_app(my_game
#       MIF_CLASS_ID 0x01099001
#       SOURCES src/main.cpp
#   )
#
# This automatically:
#   1. Includes BREW CRT / extension glue (third_party/brew_crt/*.c)
#   2. Links with tools/elf2mod/elf2mod.x and -Wl,--emit-relocs
#   3. Runs tools/elf2mod/elf2mod.exe to produce <target>.mod
#   4. Configures tools/mif/zsdk_template.mif.in and compiles/copies <target>.mif
# ==============================================================================

set(ZSDK_ROOT_DIR "${CMAKE_CURRENT_LIST_DIR}/..")

# Compile replacements into the executable so a static archive cannot hide them.
function(zsdk_enable_tracked_cpp_heap TARGET_NAME)
    target_sources(${TARGET_NAME} PRIVATE "${ZSDK_ROOT_DIR}/src/debug/tracked_new.cpp")
    if(ZSDK_BUILD_ZEEBO)
        # Replace the BREW CRT allocator (mod_malloc.c) so libc allocations from
        # every app TU (C, C++ and Rust) are accounted by the tracker.
        target_sources(${TARGET_NAME} PRIVATE "${ZSDK_ROOT_DIR}/src/debug/tracked_malloc.cpp")
    endif()
endfunction()

function(zsdk_add_brew_app TARGET_NAME)
    cmake_parse_arguments(ARG "" "MIF_CLASS_ID;MIF_APP_NAME;MIF_COMPANY;MIF_COPYRIGHT;MIF_VERSION" "SOURCES" ${ARGN})

    if(ZSDK_BUILD_ZEEBO)
        set(BREW_CRT_SOURCES
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/AEEModGen.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/AEEAppGen.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/AEEHIDButtons.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/AEEHIDThumbsticks.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/AEEMediaUtil.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/EGL_1x.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/GLES_1x.c"
            "${ZSDK_ROOT_DIR}/third_party/brew_crt/glibc_stubs.c"
        )

        if(NOT ZSDK_TRACK_APP_HEAP)
            list(APPEND BREW_CRT_SOURCES "${ZSDK_ROOT_DIR}/third_party/brew_crt/mod_malloc.c")
        endif()

        add_executable(${TARGET_NAME} ${ARG_SOURCES} ${BREW_CRT_SOURCES})
        set_target_properties(${TARGET_NAME} PROPERTIES
            SUFFIX ".elf"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps/${TARGET_NAME}"
        )

        target_include_directories(${TARGET_NAME} PRIVATE
            "${BREW_SDK_ROOT}/platform_402/BREW 4.0.2 SP19/sdk/inc"
            "${BREW_SDK_ROOT}/platform_402/BREW 4.0.2 SP19/inc"
            "${BREW_SDK_ROOT}/ogles_ext/unpacked/sdk/inc"
            "${BREW_SDK_ROOT}/zeebo_msi_extracted/BREW402SP09 IHID Extension Folder/sdk/inc"
        )

        target_compile_definitions(${TARGET_NAME} PRIVATE DYNAMIC_APP)
        target_compile_options(${TARGET_NAME} PRIVATE
            $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics>
            -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections -mlong-calls
        )

        target_link_libraries(${TARGET_NAME} PRIVATE zsdk -lm -lc -lgcc)
        target_link_options(${TARGET_NAME} PRIVATE
            -T "${ZSDK_ROOT_DIR}/tools/elf2mod/elf2mod.x"
            -nostartfiles
            --specs=nosys.specs
            -Wl,--gc-sections
            -Wl,--emit-relocs
            -Wl,--strip-debug
            -Wl,-e,AEEMod_Load
        )

        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/mod/${TARGET_NAME}"
            COMMAND "${ZSDK_ROOT_DIR}/tools/elf2mod/elf2mod.exe"
                    -output "$<TARGET_FILE_DIR:${TARGET_NAME}>/mod/${TARGET_NAME}/${TARGET_NAME}.mod"
                    "$<TARGET_FILE:${TARGET_NAME}>"
            COMMENT "Packaging mod/${TARGET_NAME}/${TARGET_NAME}.mod via elf2mod"
        )

        # ----------------------------------------------------------------------
        # Module Information File (.mif) generation
        # ----------------------------------------------------------------------
        if(ARG_MIF_CLASS_ID)
            set(ZSDK_MIF_CLASS_ID "${ARG_MIF_CLASS_ID}")
        else()
            set(ZSDK_MIF_CLASS_ID "0x01099001")
        endif()

        if(ARG_MIF_APP_NAME)
            set(ZSDK_MIF_APP_NAME "${ARG_MIF_APP_NAME}")
        else()
            set(ZSDK_MIF_APP_NAME "${TARGET_NAME}")
        endif()

        if(ARG_MIF_COMPANY)
            set(ZSDK_MIF_COMPANY "${ARG_MIF_COMPANY}")
        else()
            set(ZSDK_MIF_COMPANY "ZSDK")
        endif()

        if(ARG_MIF_COPYRIGHT)
            set(ZSDK_MIF_COPYRIGHT "${ARG_MIF_COPYRIGHT}")
        else()
            set(ZSDK_MIF_COPYRIGHT "ZSDK")
        endif()

        if(ARG_MIF_VERSION)
            set(ZSDK_MIF_VERSION "${ARG_MIF_VERSION}")
        else()
            set(ZSDK_MIF_VERSION "1.0.0")
        endif()

        set(ZSDK_GENERATED_CIF "${CMAKE_BINARY_DIR}/apps/${TARGET_NAME}/${TARGET_NAME}.cif")
        configure_file(
            "${ZSDK_ROOT_DIR}/tools/mif/zsdk_template.mif.in"
            "${ZSDK_GENERATED_CIF}"
            @ONLY
        )

        find_program(ZSDK_BREW_CIFC
            NAMES cifc cifc.exe
            HINTS
                "${BREW_SDK_ROOT}/toolset/Toolset 7.10 Rev 12.0.1549664/bin"
                "${BREW_SDK_ROOT}/platform_402/BREW 4.0.2 SP19/bin"
        )

        if(ZSDK_BREW_CIFC)
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/mif"
                COMMAND "${ZSDK_BREW_CIFC}"
                        -mif "$<TARGET_FILE_DIR:${TARGET_NAME}>/mif/${TARGET_NAME}.mif"
                        "${ZSDK_GENERATED_CIF}"
                COMMENT "Packaging mif/${TARGET_NAME}.mif via cifc (${ZSDK_MIF_CLASS_ID})"
            )
        else()
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/mif"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${ZSDK_GENERATED_CIF}"
                        "$<TARGET_FILE_DIR:${TARGET_NAME}>/mif/${TARGET_NAME}.mif"
                COMMENT "Copying configured mif/${TARGET_NAME}.mif (cifc not found)"
            )
        endif()
    else()
        add_executable(${TARGET_NAME} ${ARG_SOURCES})
        set_target_properties(${TARGET_NAME} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/apps/${TARGET_NAME}"
        )
        target_link_libraries(${TARGET_NAME} PRIVATE zsdk opengl32 user32 gdi32 winmm)
    endif()
    if(ZSDK_TRACK_APP_HEAP)
        zsdk_enable_tracked_cpp_heap(${TARGET_NAME})
        # Redirect only C application sources, never the BREW CRT.
        set(_heap_header "${ZSDK_ROOT_DIR}/include/zsdk/c/zsdk_tracked_heap.h")
        if(MSVC)
            set(_heap_include "/FI${_heap_header}")
        else()
            set(_heap_include -include "${_heap_header}")
        endif()
        foreach(_source IN LISTS ARG_SOURCES)
            if(_source MATCHES "[.]c$")
                set_property(SOURCE "${_source}" APPEND PROPERTY COMPILE_OPTIONS ${_heap_include})
            endif()
        endforeach()
    endif()
endfunction()

# Builds a pure-Lua ZSDK application using the built-in zsdk_lua_host.cpp (no C/C++ boilerplate needed).
# Pass BYTECODE (or configure with -DZSDK_LUA_BYTECODE=ON) to compile SCRIPT into stripped main.luac.
function(zsdk_add_lua_app TARGET_NAME)
    cmake_parse_arguments(ARG "BYTECODE" "SCRIPT;MIF_CLASS_ID;MIF_APP_NAME;MIF_COMPANY;MIF_COPYRIGHT;MIF_VERSION" "" ${ARGN})
    if(NOT TARGET zsdk_lua)
        return()
    endif()

    zsdk_add_brew_app(${TARGET_NAME}
        SOURCES "${ZSDK_ROOT_DIR}/bindings/lua/host/zsdk_lua_host.cpp"
        MIF_CLASS_ID "${ARG_MIF_CLASS_ID}"
        MIF_APP_NAME "${ARG_MIF_APP_NAME}"
        MIF_COMPANY "${ARG_MIF_COMPANY}"
        MIF_COPYRIGHT "${ARG_MIF_COPYRIGHT}"
        MIF_VERSION "${ARG_MIF_VERSION}"
    )

    if(ARG_MIF_APP_NAME)
        target_compile_definitions(${TARGET_NAME} PRIVATE ZSDK_LUA_APP_NAME="${ARG_MIF_APP_NAME}")
    endif()
    target_link_libraries(${TARGET_NAME} PRIVATE zsdk_lua)

    if(ARG_SCRIPT)
        get_filename_component(_SCRIPT_ABS "${ARG_SCRIPT}" ABSOLUTE)
        set(_USE_BYTECODE FALSE)
        if(ARG_BYTECODE OR ZSDK_LUA_BYTECODE)
            set(_USE_BYTECODE TRUE)
        endif()

        if(ZSDK_BUILD_ZEEBO)
            set(_SCRIPT_DIR "${CMAKE_BINARY_DIR}/apps/${TARGET_NAME}/mod/${TARGET_NAME}")
        else()
            set(_SCRIPT_DIR "${CMAKE_BINARY_DIR}/apps/${TARGET_NAME}")
        endif()

        if(_USE_BYTECODE)
            set(_SCRIPT_DEST "${_SCRIPT_DIR}/main.luac")
            set(_SCRIPT_OLD  "${_SCRIPT_DIR}/main.lua")
            if(TARGET zsdk_luac)
                set(_LUAC_CMD $<TARGET_FILE:zsdk_luac>)
                set(_LUAC_DEP zsdk_luac)
            else()
                find_program(ZSDK_LUAC_EXECUTABLE
                    NAMES zsdk_luac zsdk_luac.exe
                    HINTS
                        "${CMAKE_BINARY_DIR}/tools"
                        "${ZSDK_ROOT_DIR}/build_windows/tools"
                        "${ZSDK_ROOT_DIR}/tools"
                )
                if(NOT ZSDK_LUAC_EXECUTABLE)
                    message(FATAL_ERROR "ZSDK_LUA_BYTECODE is ON, but zsdk_luac was not found. Build the host zsdk_luac target (e.g. build_windows) first.")
                endif()
                set(_LUAC_CMD "${ZSDK_LUAC_EXECUTABLE}")
                set(_LUAC_DEP "")
            endif()
            add_custom_command(
                OUTPUT "${_SCRIPT_DEST}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${_SCRIPT_DIR}"
                COMMAND ${CMAKE_COMMAND} -E rm -f "${_SCRIPT_OLD}"
                COMMAND "${_LUAC_CMD}" -s "${_SCRIPT_ABS}" "${_SCRIPT_DEST}"
                DEPENDS "${_SCRIPT_ABS}" ${_LUAC_DEP}
                COMMENT "Compiling ${TARGET_NAME} Lua bytecode (${_SCRIPT_ABS} -> main.luac)"
                VERBATIM
            )
        else()
            set(_SCRIPT_DEST "${_SCRIPT_DIR}/main.lua")
            set(_SCRIPT_OLD  "${_SCRIPT_DIR}/main.luac")
            add_custom_command(
                OUTPUT "${_SCRIPT_DEST}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${_SCRIPT_DIR}"
                COMMAND ${CMAKE_COMMAND} -E rm -f "${_SCRIPT_OLD}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_SCRIPT_ABS}" "${_SCRIPT_DEST}"
                DEPENDS "${_SCRIPT_ABS}"
                COMMENT "Copying ${TARGET_NAME} Lua script (${_SCRIPT_ABS})"
                VERBATIM
            )
        endif()
        add_custom_target(${TARGET_NAME}_script ALL DEPENDS "${_SCRIPT_DEST}")
        add_dependencies(${TARGET_NAME} ${TARGET_NAME}_script)
    endif()
endfunction()

# Builds a pure-C99 ZSDK application using the built-in zsdk_c_host.cpp (no C++ boilerplate needed).
function(zsdk_add_c_app TARGET_NAME)
    cmake_parse_arguments(ARG "" "MIF_CLASS_ID;MIF_APP_NAME;MIF_COMPANY;MIF_COPYRIGHT;MIF_VERSION" "SOURCES" ${ARGN})
    zsdk_add_brew_app(${TARGET_NAME}
        SOURCES "${ZSDK_ROOT_DIR}/src/c/host/zsdk_c_host.cpp" ${ARG_SOURCES}
        MIF_CLASS_ID "${ARG_MIF_CLASS_ID}"
        MIF_APP_NAME "${ARG_MIF_APP_NAME}"
        MIF_COMPANY "${ARG_MIF_COMPANY}"
        MIF_COPYRIGHT "${ARG_MIF_COPYRIGHT}"
        MIF_VERSION "${ARG_MIF_VERSION}"
    )
    if(ARG_MIF_APP_NAME)
        target_compile_definitions(${TARGET_NAME} PRIVATE ZSDK_C_APP_NAME="${ARG_MIF_APP_NAME}")
    endif()
endfunction()

# Builds a pure-Rust ZSDK application using Cargo staticlib + built-in zsdk_rust_host.cpp (no C/C++ boilerplate needed).
function(zsdk_add_rust_app TARGET_NAME)
    cmake_parse_arguments(ARG "" "MANIFEST;LIB_NAME;MIF_CLASS_ID;MIF_APP_NAME;MIF_COMPANY;MIF_COPYRIGHT;MIF_VERSION" "" ${ARGN})
    find_program(ZSDK_CARGO cargo)
    if(NOT ZSDK_CARGO)
        return()
    endif()
    if(ZSDK_BUILD_ZEEBO AND NOT ZSDK_RUST_TARGET)
        set(ZSDK_RUST_TARGET "armv5te-none-eabi")
    endif()

    get_filename_component(_MANIFEST_ABS "${ARG_MANIFEST}" ABSOLUTE)
    get_filename_component(_CRATE_DIR "${_MANIFEST_ABS}" DIRECTORY)
    set(_CARGO_FEATURES "")
    set(_CARGO_BUILD_STD "")
    if(ZSDK_RUST_TARGET MATCHES "none-eabi$")
        # armv5te-none-eabi has no prebuilt core: build core+alloc from source.
        # The prebuilt linux-eabi core accesses statics via GOT_PREL relocations,
        # which elf2mod rejects — that broke any app using the alloc crate and
        # kept Rust heap allocations out of the module (and the debug panel).
        # RUSTC_BOOTSTRAP=1 enables -Zbuild-std on stable; needs rust-src.
        set(_CARGO_BUILD_STD -Zbuild-std=core,alloc)
    endif()
    if(ZSDK_TRACK_APP_HEAP)
        set(_CARGO_FEATURES --features zsdk/tracked-heap)
    endif()
    set(_RUST_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/cargo/${TARGET_NAME}/${ZSDK_TRACK_APP_HEAP}")
    if(ZSDK_RUST_TARGET)
        set(_CARGO_TARGET_FLAG --target "${ZSDK_RUST_TARGET}")
        set(_RUST_LIB_PATH "${_RUST_BUILD_DIR}/${ZSDK_RUST_TARGET}/release/lib${ARG_LIB_NAME}.a")
    elseif(MSVC)
        set(_CARGO_TARGET_FLAG "")
        set(_RUST_LIB_PATH "${_RUST_BUILD_DIR}/release/${ARG_LIB_NAME}.lib")
    else()
        set(_CARGO_TARGET_FLAG "")
        set(_RUST_LIB_PATH "${_RUST_BUILD_DIR}/release/lib${ARG_LIB_NAME}.a")
    endif()

    if(ZSDK_BUILD_ZEEBO)
        set(_CARGO_ENV ${CMAKE_COMMAND} -E env "RUSTFLAGS=-C relocation-model=static")
        if(_CARGO_BUILD_STD)
            list(APPEND _CARGO_ENV "RUSTC_BOOTSTRAP=1")
        endif()
    else()
        set(_CARGO_ENV "")
    endif()

    file(GLOB_RECURSE _RUST_SRCS CONFIGURE_DEPENDS "${_CRATE_DIR}/src/*.rs" "${_MANIFEST_ABS}"
        "${ZSDK_ROOT_DIR}/bindings/rust/zsdk/src/*.rs" "${ZSDK_ROOT_DIR}/bindings/rust/zsdk-sys/src/*.rs")
    add_custom_command(
        OUTPUT "${_RUST_LIB_PATH}"
        COMMAND ${_CARGO_ENV} "${ZSDK_CARGO}" build --manifest-path "${_MANIFEST_ABS}" --release --target-dir "${_RUST_BUILD_DIR}" ${_CARGO_TARGET_FLAG} ${_CARGO_BUILD_STD} ${_CARGO_FEATURES}
        DEPENDS ${_RUST_SRCS} "${ZSDK_ROOT_DIR}/bindings/rust/zsdk/Cargo.toml"
        WORKING_DIRECTORY "${_CRATE_DIR}"
        COMMENT "Building Rust staticlib ${ARG_LIB_NAME}"
        USES_TERMINAL
    )
    add_custom_target(${TARGET_NAME}_rust_lib DEPENDS "${_RUST_LIB_PATH}")

    zsdk_add_brew_app(${TARGET_NAME}
        SOURCES "${ZSDK_ROOT_DIR}/bindings/rust/host/zsdk_rust_host.cpp"
        MIF_CLASS_ID "${ARG_MIF_CLASS_ID}"
        MIF_APP_NAME "${ARG_MIF_APP_NAME}"
        MIF_COMPANY "${ARG_MIF_COMPANY}"
        MIF_COPYRIGHT "${ARG_MIF_COPYRIGHT}"
        MIF_VERSION "${ARG_MIF_VERSION}"
    )
    if(ARG_MIF_APP_NAME)
        target_compile_definitions(${TARGET_NAME} PRIVATE ZSDK_RUST_APP_NAME="${ARG_MIF_APP_NAME}")
    endif()
    add_dependencies(${TARGET_NAME} ${TARGET_NAME}_rust_lib)
    target_link_libraries(${TARGET_NAME} PRIVATE "${_RUST_LIB_PATH}" zsdk)
endfunction()
