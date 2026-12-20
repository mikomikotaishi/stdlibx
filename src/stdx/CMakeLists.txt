file(GLOB_RECURSE STDX_MODULES *.cppm)

if(BUILD_STATIC_LIBS)
    add_library(stdlibx_stdx STATIC)
else()
    add_library(stdlibx_stdx SHARED)
endif()

target_sources(stdlibx_stdx
    PUBLIC
    FILE_SET CXX_MODULES FILES
    ${STDX_MODULES}
)

# Serialize the two partitions whose global module fragment textually includes a
# C++ library header (<gmpxx.h>, <gsl/gsl>) against the rest of the module build.
# Compiled concurrently with the other heavy :main consumers, GCC 16's module
# reader intermittently raises a spurious "conflicting type for imported
# declaration" as those headers' copy of a std hidden friend races :main's
# re-exported import std. A per-source JOB_POOL_COMPILE (the depth-1
# stdexec_serial pool from the top-level CMakeLists) pins just these two to one
# at a time; every other .cppm still builds in parallel. See the pool's
# definition for the full rationale. The property is a no-op under non-Ninja
# generators, which is fine - the race has only been observed under Ninja.
set_source_files_properties(
    "${CMAKE_CURRENT_SOURCE_DIR}/math.gmp.cppm"
    "${CMAKE_CURRENT_SOURCE_DIR}/stdx.gsl.cppm"
    PROPERTIES JOB_POOL_COMPILE stdexec_serial
)

configure_cpp_module_target(stdlibx_stdx)

target_include_directories(stdlibx_stdx 
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../../include>
)

if(STDLIB_NAME_GCC)
    target_link_libraries(stdlibx_stdx PUBLIC stdc++exp)
endif()

add_library(stdlibx::stdx ALIAS stdlibx_stdx)

if(COMPILER_APPLE_CLANG)
    target_compile_definitions(stdlibx_stdx PRIVATE COMPILER_APPLE_CLANG)
elseif(COMPILER_CLANG)
    target_compile_definitions(stdlibx_stdx PRIVATE COMPILER_CLANG)
elseif(COMPILER_GCC)
    target_compile_definitions(stdlibx_stdx PRIVATE COMPILER_GCC)
elseif(COMPILER_MSVC)
    target_compile_definitions(stdlibx_stdx PRIVATE COMPILER_MSVC)
endif()

if(ARCH_X86_64)
    target_compile_definitions(stdlibx_stdx PRIVATE ARCH_X86_64)
elseif(ARCH_X86)
    target_compile_definitions(stdlibx_stdx PRIVATE ARCH_X86)
elseif(ARCH_ARM64)
    target_compile_definitions(stdlibx_stdx PRIVATE ARCH_ARM64)
elseif(ARCH_ARM)
    target_compile_definitions(stdlibx_stdx PRIVATE ARCH_ARM)
endif()

if(STDLIBX_EXPORT_IMPORT_STD)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXPORT_IMPORT_STD)
endif()

if(STDLIBX_IMPLICIT_USING_CORE)
    # PUBLIC: needed by stdx.cppm itself (controls export using namespace
    # stdx::core) AND useful for consumers - they can check the macro to
    # decide whether to redeclare the using-directive in their own TU.
    target_compile_definitions(stdlibx_stdx PUBLIC STDLIBX_IMPLICIT_USING_CORE)
endif()

if(STDLIBX_IMPLICIT_USING_LITERALS)
    target_compile_definitions(stdlibx_stdx PUBLIC STDLIBX_IMPLICIT_USING_LITERALS)
endif()

if(STDLIBX_EXPERIMENTAL_STD)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXPERIMENTAL_STD)
endif()

if(STDLIBX_COMPILE_EXPERIMENTAL_HEADERS)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_COMPILE_EXPERIMENTAL_HEADERS)
endif()

if(STDLIBX_EXTENSIONS_COMPILE_ARCH_LIBRARY)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_ARCH_LIBRARY)
endif()

if(STDLIBX_EXTENSIONS_COMPILE_LUA_LIBRARY AND Lua_FOUND)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_LUA_LIBRARY)
    target_link_libraries(stdlibx_stdx PUBLIC Lua::Lua)
endif()

# Both the system find_package path and the source fallback in Dependencies.cmake
# expose the same OpenSSL::Crypto imported target (carrying its own include dirs),
# so one branch covers both - no Sodium_FOUND-style fork is needed. libssl is
# linked separately when the TLS work in stdx::net lands.
if(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY)
    # libcrypto backs stdx::crypto; libssl backs the TLS stream in stdx::net
    # (net/tls.inl). OpenSSL::SSL already pulls in OpenSSL::Crypto transitively,
    # but both are named so the dependency is explicit at each use site.
    target_link_libraries(stdlibx_stdx PUBLIC OpenSSL::Crypto OpenSSL::SSL)
endif()

if(STDLIBX_EXTENSIONS_COMPILE_MICROSOFT_GUIDELINES_SUPPORT_LIBRARY)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_MICROSOFT_GUIDELINES_SUPPORT_LIBRARY)
    target_link_libraries(stdlibx_stdx PRIVATE Microsoft.GSL::GSL)
endif()

# Second line of defence behind the implicit-include-directory handling in the
# top-level CMakeLists, which is where the SDK-shadowing problem is actually
# solved. This exists because that fix needs the SDK's exact path to compare
# against, and the first version of it needed CMAKE_OSX_SYSROOT specifically -
# which a Homebrew clang leaves empty, so it matched nothing and silently did
# nothing at all.
#
# These match on ".sdk/" instead, so they hold whether or not the SDK was located.
# Any directory inside a .sdk is one the compiler already searches, in the order
# it chose, so naming it on a command line can only move it too early.
function(stdlibx_drop_sysroot_includes target)
    if(NOT APPLE OR NOT TARGET ${target})
        return()
    endif()

    get_target_property(_dirs ${target} INTERFACE_INCLUDE_DIRECTORIES)
    if(NOT _dirs)
        return()
    endif()

    set(_kept "")
    foreach(_dir IN LISTS _dirs)
        if(NOT _dir MATCHES "\\.sdk/")
            list(APPEND _kept "${_dir}")
        endif()
    endforeach()

    if(NOT _kept STREQUAL "${_dirs}")
        message(STATUS "Dropping SDK-internal include directories from ${target}")
        set_target_properties(${target} PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${_kept}")
    endif()
endfunction()

# The same directories, reached through a plain variable rather than a target.
function(stdlibx_without_sysroot out)
    set(_kept "")
    foreach(_dir IN LISTS ARGN)
        if(APPLE AND _dir MATCHES "\\.sdk/")
            continue()
        endif()
        list(APPEND _kept "${_dir}")
    endforeach()
    set(${out} "${_kept}" PARENT_SCOPE)
endfunction()

find_package(ODBC QUIET)
stdlibx_drop_sysroot_includes(ODBC::ODBC)
if(STDLIBX_EXTENSIONS_COMPILE_SQL_LIBRARY AND ODBC_FOUND)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_SQL_LIBRARY)
    target_link_libraries(stdlibx_stdx PUBLIC ODBC::ODBC)
elseif(STDLIBX_EXTENSIONS_COMPILE_SQL_LIBRARY)
    message(WARNING "ODBC not found. Skipping SQL extension.")
endif()

if(STDLIBX_EXTENSIONS_COMPILE_NVIDIA_STDEXEC_LIBRARY AND TARGET STDEXEC::stdexec)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_NVIDIA_STDEXEC_LIBRARY)
    # Enable the reactor's coroutine-task driver: Reactor::run_until and the
    # async operations layered on it, including Process::wait_async. PUBLIC so
    # the declaration is baked into the module BMI (needed to compile the bodies)
    # and is also visible to consumers that call run_until. Gated on the stdexec
    # backend because the whole surface needs std::execution, which only that
    # backend provides here. See net/async.inl for the history.
    target_compile_definitions(stdlibx_stdx PUBLIC STDLIBX_NET_ASYNC_TASKS)
    # The stdexec module carries its own parallel-scheduler backend, so
    # linking it is all that is needed (see cmake/Dependencies.cmake).
    target_link_libraries(stdlibx_stdx PUBLIC STDEXEC::stdexec)
elseif(STDLIBX_EXTENSIONS_COMPILE_NVIDIA_STDEXEC_LIBRARY)
    message(WARNING "stdexec not found. Skipping stdexec extension.")
endif()

if(STDLIBX_EXTENSIONS_COMPILE_MATH_GMP_LIBRARY)
    if(GMP_FOUND)
        target_include_directories(stdlibx_stdx PUBLIC ${GMP_INCLUDE_DIRS})
    else()
        add_dependencies(stdlibx_stdx gmp_external)
    endif()

    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_MATH_GMP_LIBRARY)
    target_link_libraries(stdlibx_stdx PUBLIC GMP::GMPXX GMP::GMP)
endif()

if(STDLIBX_EXTENSIONS_COMPILE_ZIP_LIBRARY)
    target_compile_definitions(stdlibx_stdx PRIVATE STDLIBX_EXTENSIONS_COMPILE_ZIP_LIBRARY)

    if(ZLIB_FOUND)
        stdlibx_without_sysroot(_stdlibx_zlib_includes ${ZLIB_INCLUDE_DIRS})
        target_include_directories(stdlibx_stdx PUBLIC ${_stdlibx_zlib_includes})
    endif()

    stdlibx_drop_sysroot_includes(ZLIB::ZLIB)
    target_link_libraries(stdlibx_stdx PUBLIC ZLIB::ZLIB)
endif()

# Platform audio / OS-API libraries. The os module's .inl wrappers
# re-export raw C functions (snd_pcm_open, CreateFile, AudioObjectGetPropertyData,
# MIDIClientCreate, ...) via using-declarations - those declarations need
# the underlying symbols at link time. Use PUBLIC so downstream consumers
# of stdlibx_stdx pick them up transitively.

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # ALSA - PCM (sampled audio) + sequencer + raw MIDI. CMake ships
    # FindALSA, which provides ALSA::ALSA and ALSA_FOUND.
    find_package(ALSA QUIET)
    if(ALSA_FOUND)
        message(STATUS "ALSA found - linking stdx::os::linux::alsa to ALSA::ALSA")
        target_link_libraries(stdlibx_stdx PUBLIC ALSA::ALSA)
    else()
        message(WARNING "ALSA not found - stdx::audio::sampled on Linux will be a stub.\n"
                        "Install libasound2-dev / alsa-lib-devel and reconfigure.")
    endif()
elseif(APPLE)
    # macOS / iOS frameworks. Audio/MIDI live in CoreAudio + AudioUnit +
    # AudioToolbox + CoreMIDI; CoreFoundation underpins everything.
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    find_library(COREAUDIO_FRAMEWORK     CoreAudio     REQUIRED)
    find_library(AUDIOUNIT_FRAMEWORK     AudioUnit     REQUIRED)
    find_library(AUDIOTOOLBOX_FRAMEWORK  AudioToolbox  REQUIRED)
    find_library(COREMIDI_FRAMEWORK      CoreMIDI      REQUIRED)
    target_link_libraries(stdlibx_stdx PUBLIC
        ${COREFOUNDATION_FRAMEWORK}
        ${COREAUDIO_FRAMEWORK}
        ${AUDIOUNIT_FRAMEWORK}
        ${AUDIOTOOLBOX_FRAMEWORK}
        ${COREMIDI_FRAMEWORK}
    )
elseif(WIN32)
    # Win32 system libraries grouped by what the os/win32 wrappers touch:
    #   winmm    : mmsystem.h (waveOut/waveIn + midiOut/midiIn) - used
    #              by stdx/os/win32/mmsystem.inl, also the WinMM MIDI
    #              backend the audio module will use.
    #   ole32    : CoCreateInstance + COM ABI used by WASAPI
    #              (IMMDeviceEnumerator, IAudioClient, ...) and WIC.
    #   propsys  : PropVariant / IPropertyStore (needed by WASAPI device
    #              enumeration for FriendlyName etc.).
    #   uuid     : Statically-linked GUID definitions (CLSID_MMDeviceEnumerator,
    #              IID_IMMDeviceEnumerator, ...).
    #   mmdevapi : IMMDevice / IMMDeviceEnumerator implementation library.
    #   ws2_32   : Winsock 2 (stdx/os/win32/winsock.inl).
    #   shell32  : ShellExecute, SHFileOperation, ... (shellapi.inl).
    #   comctl32 : Common controls (commctrl.inl).
    #   crypt32  : CryptoAPI (wincrypt.inl).
    #   dwmapi   : Desktop Window Manager (dwmapi.inl).
    #   dbghelp  : Sym* + StackWalk64 + MiniDumpWriteDump (dbghelp.inl).
    #   user32 / gdi32 / advapi32 : the rest of the Win32 surface
    #              (windows.h functions reached via windows_base.inl,
    #              fileapi.inl, process.inl, synchapi.inl, etc.).
    target_link_libraries(stdlibx_stdx PUBLIC
        winmm
        ole32
        oleaut32
        propsys
        uuid
        mmdevapi
        ws2_32
        shell32
        comctl32
        crypt32
        dwmapi
        dbghelp
        user32
        gdi32
        advapi32
        kernel32
    )
endif()

set_target_properties(stdlibx_stdx PROPERTIES
    CXX_STANDARD ${STDLIBX_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(STDLIBX_USE_RESERVED_STD_IDENTIFIERS)
    target_compile_definitions(stdlibx_stdx PRIVATE 
        STDLIBX_NO_RESERVED_STD_MODULE
        STDLIBX_NO_RESERVED_STD_NAMESPACE
    )
endif()

# The contract-violation handler for test binaries. Linking this object library
# into a test executable replaces the default handler with one that routes
# violations into stdx::test, so a violated contract becomes a test failure
# instead of process termination. An object library so the definition is always
# pulled into the link without being referenced, and deliberately not folded
# into stdlibx_stdx so ordinary consumers keep the default handler. The
# definition is weak: a test binary that defines its own handler overrides it
# without a duplicate-symbol error. The source compiles to an empty translation
# unit when the compiler has no contracts.
add_library(stdlibx_test_contracts OBJECT
    ${CMAKE_CURRENT_SOURCE_DIR}/details/contract_violation_handler.cpp)
target_link_libraries(stdlibx_test_contracts PRIVATE stdlibx)
add_dependencies(stdlibx_test_contracts stdlibx::stdx)
set_target_properties(stdlibx_test_contracts PROPERTIES
    POSITION_INDEPENDENT_CODE ON)
if(COMMAND configure_cpp_module_target)
    configure_cpp_module_target(stdlibx_test_contracts)
endif()

# Says which dependency is responsible if an SDK-internal include directory is
# still reaching the compiler. The failure it guards against is a compile error
# thrown from inside the macOS SDK, on a type like __uint32_t, naming files this
# project never mentions - so the connection back to a find_package() result is
# not one anybody makes from the error alone. Better to name the target here, at
# configure time, than to work it back from a build log.
if(APPLE)
    get_target_property(_stdlibx_linked stdlibx_stdx LINK_LIBRARIES)
    foreach(_stdlibx_dep IN LISTS _stdlibx_linked)
        if(NOT TARGET ${_stdlibx_dep})
            continue()
        endif()
        get_target_property(_stdlibx_dep_dirs ${_stdlibx_dep} INTERFACE_INCLUDE_DIRECTORIES)
        foreach(_stdlibx_dep_dir IN LISTS _stdlibx_dep_dirs)
            if(_stdlibx_dep_dir MATCHES "\\.sdk/")
                message(WARNING
                    "${_stdlibx_dep} still contributes the SDK-internal include directory\n"
                    "  ${_stdlibx_dep_dir}\n"
                    "which shadows the compiler's own stddef.h and stdint.h. Add it to "
                    "CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES, or strip it with "
                    "stdlibx_drop_sysroot_includes(${_stdlibx_dep}).")
            endif()
        endforeach()
    endforeach()
endif()
