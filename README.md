# `stdlibx`

## Overview

This is a framework that wraps the C++ Standard Library, in an API more consistent with standard libraries of other languages, while also extending it with additional features. The main purpose is to create a "batteries-included" standard library experience that is more enjoyable and familiar to use, while remaining compatible (to some degree) with the original standard library.

The guiding vision is simple: a Java/C#-style expansive, elegant library for C++, that sits right on top of the original standard library (or an "enhanced" standard library). Comparable to POCO more than Boost (as a unified single library rather than collection of libraries).

The motivation for creating this was that at the time, support for `import std;` was very poor (especially on CMake), a personal dislike of ISO C++'s usage of snake_case for class names, and a dislike of the flat `std::` namespace.

The main features of this repackaging of the standard library are:

- Symbols follow Rust naming conventions (object type names in PascalCase, constants in UPPER_SNAKE_CASE, variables and methods in snake_case, no `_t` nonsense at all)
  - While I personally would have preferred methods to be in camelCase (like in Java), this would have been too much work to rename existing functions and methods, for very little gain.
  - Perhaps in the future I might wrap all standard library classes using private inheritance, but this may be a gargantuan effort and not in the scope of the project at the present.
- Splitting the standard library into sub-namespaces (in constrast to the ISO C++ `std::` namespace which is largely flat).
  - The divisions try to follow the Rust standard library modules, but also take inspiration from the Java standard library.

> **WARNING:** As this library is still under development, it is not stable and does not have a stable release. Furthermore, many features do not yet work, or require inelegant workarounds. These issues will only be resolved as development continues. We accept all issues/reports or pull requests for fixes.

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)

### Requirements

> **WARNING:** This library is primarily tested with Clang and GCC, and MSVC support is not yet confirmed.

Requires a minimum of C++26. This library is tested with libstdc++ (GCC) as the default standard library. and has not yet been tested with or MSVC STL. This library expects a minimum of C++26 features, but provides feature-test macro guarding as appropriate.

> **WARNING:** Clang libc++ support lags behind GCC libstdc++ tremendously, and some feature-test macros are incorrectly activated on libc++ despite incomplete support. As such, it is recommended to use libstdc++.

Note that currently, Clang module support is far superior to that of GCC, and thus more features are supported on Clang due to certain bugs (such as compiler crashes and conflicting definition loads) on GCC. Many of these are beyond my ability to solve unfortunately.

> **Note:** The `std::execution` (senders/receivers) support in `stdx::exec::*` is backed by the NVIDIA stdexec library, which is built from source as its own C++ module (`import stdexec;`) and works with both Clang and GCC. It is currently pinned to a fork commit carrying the module fixes from [NVIDIA/stdexec#2473](https://github.com/NVIDIA/stdexec/pull/2473); set `FETCHCONTENT_SOURCE_DIR_STDEXEC` to build a local checkout instead of fetching. Turning it off (`-DSTDLIBX_EXTENSIONS_COMPILE_NVIDIA_STDEXEC_LIBRARY=OFF`) leaves `STDLIBX_EXECUTION_AVAILABLE` undefined and compiles out everything that depends on it (`stdx::exec::Task`, the reactor's asynchronous operations, `Process::wait_async`, and related features).

Because the library is built on `import std`, **Apple Clang cannot build it**. Apple's toolchain does not ship the `std` module sources. Configuration rejects Apple Clang with an error. Use one of:

- **Upstream LLVM Clang + libc++** (supported): `brew install llvm cmake ninja`, then build with `CC=/opt/homebrew/opt/llvm/bin/clang CXX=/opt/homebrew/opt/llvm/bin/clang++ make`
- **GCC 15+ + libstdc++** (experimental, untested): `brew install gcc`, then build with `CC=gcc-16 CXX=g++-16 make`

`STDLIB=libstdc++` is rejected under Clang **on macOS only**: modern macOS does not ship GNU libstdc++ at all, so there is nothing to compile or link against.

### Comparison

#### Pros

- A clean API that is more in line with what C++ style should be (in my opinion), as well as that of other languages.
- More features that ought to be part of the standard library, in a clean, C++-style interface.
- Consistently updated (but is currently in-development and may be subject to unstable, API-breaking changes).

#### Cons

- Non-standard, obviously. Features are obviously dependent on what is supported by vendors, and different compilers may have different challenges building this library.
- This library is developed independently. While we accept feature requests, pull requests, and improvements from everyone, do note that support is limited due to the limited resources.
- Because of its limited development resources, bugs are bound to arise in independently-developed parts.
- Often relies on cutting or bleeding-edge features, which may not be suitable for stability-priority projects. Development is currently unstable, and no stable release exists (yet).
- Seeing as this is a library on top of another library with additional features, it may increase compile times on your project, or even increase binary size. The library takes less than a minute on Clang and less than 2 minutes on GCC to build on my (modest) hardware, including tests and examples.
- No support for headers. The library likely will not ever support headers, as it makes extensive use of `using` statements (and is designed to encourage their usage), and any attempt to simultaneously support headers and modules would likely clutter the code with preprocessor directives and ugly macros.

### Features

- Everything included in the C++ standard library
- Additional ease-of-use classes and Java-style utility classes (`stdx::core::System`, `stdx::core::Integer`, `stdx::core::Character`, `stdx::core::Math`)
- A higher-level API for C++ `std::meta` reflection (in `stdx::meta::reflect`)
- An improved chronology library based on `java.time.chrono` (in `stdx::time::chrono`)
- Minimal wrappers over the GNU C library, Win32 API, and Linux headers, where possible (in `stdx::os`)
- A JDBC-style ODBC wrapper (with `stdx::sql`)
- A dependency injection framework (in `stdx::inject`)
- LINQ-style queries (`stdx::ranges::Query`) wrapping over `std::views::*`
- Logging (`stdx::util::logging`)
- Minimal wrappers over Lua headers (`stdx::lua`)
- And more!

> **NOTE:** Some parts of this library may be third-party or re-exports of existing libraries, and thus not entirely original code. Code that originates from third party will be adequately attributed, but if there are any issues or concerns, please do not hesitate to contact me.

Some third-party libraries used here (as optional dependencies) include:

- [gmplib](https://gmplib.org/)
- [OpenSSL](https://www.openssl.org/)
- [zlib](https://zlib.net/)

## Example

```cpp
import stdx;

using stdx::collections::Vector;
using stdx::fs::DirectoryEntry;
using stdx::fs::DirectoryIterator;
using stdx::fs::Path;
using stdx::ranges::Query;

int main(int argc, char* argv[]) {
    Path dir = stdx::fs::current_path();

    DirectoryIterator current_dir(dir);
    Vector<DirectoryEntry> files{
        current_dir.begin(),
        current_dir.end(),
        [](const DirectoryEntry& entry) -> bool { return stdx::fs::is_regular_file(entry); }
    };

    // Use LINQ-style query to find the largest .txt file
    DirectoryEntry result = Query<Vector<DirectoryEntry>>::from(files)
        .filter([](const DirectoryEntry& entry) -> bool { return entry.path().extension() == ".txt"; })
        .order_by([](const DirectoryEntry& entry) -> i64 { return -stdx::fs::file_size(entry); })
        .transform([](const DirectoryEntry& entry) -> Tuple<Path, u64> { return Tuple{entry.path(), stdx::fs::file_size(entry)}; })
        .first_or_default();

    if (result) {
        const auto& [path, size] = *result;
        System::out.println("Largest .txt file: {} ({} bytes)", path, size);
    } else {
        System::out.println("No .txt files found in directory: {}", dir);
    }

    return System::EXIT_SUCCESS;
}
```

## Build

This supports building using CMake and XMake.

Make (calls CMake):

```sh
make
```

CMake:

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

XMake:

```sh
xmake
```

## Tests

Testing is enabled with the CMake flag `STDLIBX_BUILD_TESTS`. Various tests for sections of the library are provided. Test executables, once built, can be found at `./build/tests/`.

Assets from the following places are used:

- [SimTheNep/Touhou_6_SD-90_MIDI_Collection](https://github.com/SimTheNep/Touhou_6_SD-90_MIDI_Collection/tree/main), for MIDI and WAV files
- [Lumines_Block_Challenge_MIDI (MediaFire)](https://www.mediafire.com/file/2u0c411wovcpyjo/Lumines_Block_Challenge_MIDI.zip/file) for MIDI files

If you are the owner of any of these assets and would like them removed from this repository, do not hesitate to contact me.

## Contributing

Pull requests are always welcome - if you like this library and wish to contribute or solve bugs, feel free to make improvements.
