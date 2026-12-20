include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

find_package(Lua QUIET)
if(STDLIBX_EXTENSIONS_COMPILE_LUA_LIBRARY AND Lua_FOUND)
    if(NOT TARGET Lua::Lua)
        add_library(Lua::Lua INTERFACE IMPORTED)
        set_target_properties(Lua::Lua PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${LUA_INCLUDE_DIR}"
            INTERFACE_LINK_LIBRARIES "${LUA_LIBRARIES}"
        )
    endif()
elseif(STDLIBX_EXTENSIONS_COMPILE_LUA_LIBRARY)
    # Reached only when the extension is wanted and Lua is genuinely absent. The
    # earlier spelling of this was a plain else(), so it also fired when the
    # extension had been switched off on purpose - which every GCC build with
    # reflection enabled does - and reported a missing dependency that was sitting
    # right there. Two different situations should not share one message.
    message(WARNING "Lua not found. Skipping Lua extension.")
endif()

find_package(Microsoft.GSL QUIET)
if(STDLIBX_EXTENSIONS_COMPILE_MICROSOFT_GUIDELINES_SUPPORT_LIBRARY AND Microsoft.GSL_FOUND)
    message(STATUS "Found Microsoft GSL")
elseif(STDLIBX_EXTENSIONS_COMPILE_MICROSOFT_GUIDELINES_SUPPORT_LIBRARY)
    message(STATUS "Microsoft GSL not found. Fetching Microsoft GSL from microsoft/gsl...")
    CPMAddPackage(
        NAME Microsoft.GSL
        GIT_REPOSITORY "https://github.com/microsoft/GSL"
        GIT_TAG "v4.2.2"
        GIT_SHALLOW ON
    )
endif()

# OpenSSL backs stdx::crypto (libcrypto) and, later, TLS for stdx::net (libssl).
# FindOpenSSL ships with CMake, so there is no module to vendor the way libsodium
# needed one. The system copy is preferred and is present almost everywhere this
# builds - every Linux distro's libssl-dev, Homebrew's openssl@3, and the GitHub
# runners all provide it - so the normal path compiles no OpenSSL at all.
#
# The source fallback mirrors the GMP block below: an ExternalProject that runs
# OpenSSL's own Configure, built only when the system copy is genuinely absent.
# It deliberately keeps ssl/tls enabled for the upcoming HTTPS work and strips
# only what this project never uses (tests, docs, the openssl app, the legacy
# provider and engines), because OpenSSL is monolithic and does not support
# selecting individual algorithms.
find_package(OpenSSL QUIET)
if(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY AND OpenSSL_FOUND)
    message(STATUS "Found OpenSSL: ${OPENSSL_CRYPTO_LIBRARY} (found version \"${OPENSSL_VERSION}\")")
elseif(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY)
    message(STATUS "OpenSSL not found. Building OpenSSL from official source tarball...")
    include(ExternalProject)

    # A statically linked libcrypto pulls in pthreads and dlopen; the system
    # find_package path gets these transitively, so the fallback must supply
    # them explicitly.
    find_package(Threads REQUIRED)

    set(OPENSSL_FALLBACK_VERSION "3.5.1")

    # no-shared keeps the fallback self-contained (no runtime .so to locate);
    # the remaining no-* options drop subsystems this project never calls while
    # leaving ssl/tls in place for stdx::net. --gc-sections at the consuming
    # link step then discards the unreferenced object code.
    ExternalProject_Add(
        openssl_external
        URL https://www.openssl.org/source/openssl-${OPENSSL_FALLBACK_VERSION}.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        CONFIGURE_COMMAND <SOURCE_DIR>/Configure
            --prefix=<INSTALL_DIR>
            --openssldir=<INSTALL_DIR>/ssl
            no-shared no-tests no-docs no-apps
            no-deprecated no-engine no-legacy no-comp
        BUILD_COMMAND make
        INSTALL_COMMAND make install_sw
        BUILD_BYPRODUCTS
            <INSTALL_DIR>/lib/libssl.a
            <INSTALL_DIR>/lib/libcrypto.a
    )

    ExternalProject_Get_Property(openssl_external INSTALL_DIR)
    set(OPENSSL_FALLBACK_INCLUDE_DIR "${INSTALL_DIR}/include")
    # Create the include dir up front so INTERFACE_INCLUDE_DIRECTORIES can point
    # at a path that exists at configure time (the headers arrive at build time).
    file(MAKE_DIRECTORY "${OPENSSL_FALLBACK_INCLUDE_DIR}")

    set(OPENSSL_FALLBACK_CRYPTO_LIBRARY "${INSTALL_DIR}/lib/libcrypto.a")
    set(OPENSSL_FALLBACK_SSL_LIBRARY "${INSTALL_DIR}/lib/libssl.a")

    add_library(OpenSSL::Crypto UNKNOWN IMPORTED GLOBAL)
    set_target_properties(OpenSSL::Crypto PROPERTIES
        IMPORTED_LOCATION "${OPENSSL_FALLBACK_CRYPTO_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_FALLBACK_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "Threads::Threads;${CMAKE_DL_LIBS}"
    )
    add_dependencies(OpenSSL::Crypto openssl_external)

    add_library(OpenSSL::SSL UNKNOWN IMPORTED GLOBAL)
    set_target_properties(OpenSSL::SSL PROPERTIES
        IMPORTED_LOCATION "${OPENSSL_FALLBACK_SSL_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${OPENSSL_FALLBACK_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "OpenSSL::Crypto"
    )
    add_dependencies(OpenSSL::SSL openssl_external)

    message(STATUS "Found OpenSSL: ${OPENSSL_FALLBACK_CRYPTO_LIBRARY} (found version \"${OPENSSL_FALLBACK_VERSION}\")")
endif()

find_package(GMP QUIET MODULE)
if(STDLIBX_EXTENSIONS_COMPILE_MATH_GMP_LIBRARY AND GMP_FOUND)
    if(GMP_VERSION)
        message(STATUS "Found GMP: ${GMP_CXX_LIBRARIES} (found version \"${GMP_VERSION}\")")
    else()
        message(STATUS "Found GMP: ${GMP_CXX_LIBRARIES}")
    endif()
elseif(STDLIBX_EXTENSIONS_COMPILE_MATH_GMP_LIBRARY)
    message(STATUS "GMP not found. Building GMP from official source tarball...")
    include(ExternalProject)

    ExternalProject_Add(
        gmp_external
        URL https://gmplib.org/download/gmp/gmp-6.3.0.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        CONFIGURE_COMMAND <SOURCE_DIR>/configure --prefix=<INSTALL_DIR> --enable-cxx --disable-shared --enable-static --with-pic
        BUILD_COMMAND make
        INSTALL_COMMAND make install
    )

    ExternalProject_Get_Property(gmp_external INSTALL_DIR)
    set(GMP_FALLBACK_INCLUDE_DIR "${INSTALL_DIR}/include")
    set(GMP_FALLBACK_C_LIBRARY "${INSTALL_DIR}/lib/libgmp.a")
    set(GMP_FALLBACK_CXX_LIBRARY "${INSTALL_DIR}/lib/libgmpxx.a")
    set(GMP_FALLBACK_VERSION "6.3.0")
    message(STATUS "Found GMP: ${GMP_FALLBACK_CXX_LIBRARY} (found version \"${GMP_FALLBACK_VERSION}\")")

    add_library(GMP::GMP UNKNOWN IMPORTED GLOBAL)
    set_target_properties(GMP::GMP PROPERTIES
        IMPORTED_LOCATION "${GMP_FALLBACK_C_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${GMP_FALLBACK_INCLUDE_DIR}"
    )

    add_library(GMP::GMPXX UNKNOWN IMPORTED GLOBAL)
    set_target_properties(GMP::GMPXX PROPERTIES
        IMPORTED_LOCATION "${GMP_FALLBACK_CXX_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${GMP_FALLBACK_INCLUDE_DIR}"
        INTERFACE_LINK_LIBRARIES "GMP::GMP"
    )

    add_dependencies(GMP::GMP gmp_external)
    add_dependencies(GMP::GMPXX gmp_external)
endif()

find_package(ZLIB QUIET)
if(STDLIBX_EXTENSIONS_COMPILE_ZIP_LIBRARY AND ZLIB_FOUND)
    if(ZLIB_VERSION)
        message(STATUS "Found ZLIB: ${ZLIB_LIBRARIES} (found version \"${ZLIB_VERSION}\")")
    else()
        message(STATUS "Found ZLIB: ${ZLIB_LIBRARIES}")
    endif()
elseif(STDLIBX_EXTENSIONS_COMPILE_ZIP_LIBRARY)
    message(STATUS "ZLIB not found. Fetching ZLIB from madler/zlib...")

    CPMAddPackage(
        NAME ZLIB
        GIT_REPOSITORY https://github.com/madler/zlib.git
        GIT_TAG 1.3.2
        GIT_SHALLOW TRUE
    )

    if(NOT TARGET ZLIB::ZLIB)
        if(TARGET zlibstatic)
            add_library(ZLIB::ZLIB ALIAS zlibstatic)
        elseif(TARGET zlib)
            add_library(ZLIB::ZLIB ALIAS zlib)
        endif()
    endif()

    if(NOT TARGET ZLIB::ZLIB)
        message(FATAL_ERROR "Fetched zlib, but no usable ZLIB target was found.")
    endif()

    message(STATUS "Found ZLIB: ${ZLIB_BINARY_DIR} (found version \"1.3.2\")")
endif()

if(STDLIBX_EXTENSIONS_COMPILE_NVIDIA_STDEXEC_LIBRARY)
    message(STATUS "Building stdexec as a C++ module (import stdexec;)")

    set(STDEXEC_BUILD_MODULES ON CACHE BOOL "Build stdexec's C++ module" FORCE)
    set(STDEXEC_BUILD_PARALLEL_SCHEDULER OFF CACHE BOOL "The stdexec module carries the parallel-scheduler backend" FORCE)
    set(STDEXEC_BUILD_TESTS OFF CACHE BOOL "Disable stdexec tests" FORCE)
    set(STDEXEC_BUILD_EXAMPLES OFF CACHE BOOL "Disable stdexec examples" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "Disable third-party tests" FORCE)

    CPMAddPackage(
        NAME stdexec
        GIT_REPOSITORY https://github.com/NVIDIA/stdexec.git
        GIT_TAG 9fe9b37f7dacc629998acafc0ff800811d800cb1
    )

    if(NOT TARGET STDEXEC::stdexec AND TARGET stdexec)
        add_library(STDEXEC::stdexec ALIAS stdexec)
    endif()
    if(NOT TARGET STDEXEC::stdexec)
        message(FATAL_ERROR "Fetched stdexec, but no usable STDEXEC::stdexec target was found.")
    endif()

    # The module is an OBJECT library whose objects end up inside our shared
    # libstdlibx_stdx, so they must be position-independent (its thread-local
    # trampoline state otherwise fails to link: "local-exec is incompatible
    # with -shared").
    set_target_properties(stdexec PROPERTIES POSITION_INDEPENDENT_CODE ON)

    message(STATUS "Found stdexec: ${stdexec_SOURCE_DIR} (module build)")
endif()
