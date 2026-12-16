
#pragma once

/* Pre-Compiled Header
 * Keeps all includes in the same place and makes the include order easier and straightforward
 * This is also typically *much* faser for the compilers/linkers to deal with */

/* The monolithic build is the fat build: mini-library self-includes
 * are off here, so primitive headers compile against the full
 * library. `TYON_MINI_LIBRARY` controls include ordering ONLY
 * (self-includes vs this header) — it must never gate logic;
 * behavior differences belong to the allocator/interface choice. */
#ifndef TYON_MINI_LIBRARY
    #define TYON_MINI_LIBRARY 0
#endif

// -- Platform Specific --
// These have to be included before stblib or naughty macros will be bypassed by stdlib including
// platform specific headers...

// Linux
#if defined(__gnu_linux) || defined(__linux__)
    #include <fcntl.h>
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <unistd.h>

// Windows
#elif defined(_WIN32)
    // Set version for GetLogicalProcessorInformationEx
    #define _WIN32_WINNT 0x0601
    #define WIN32_LEAN_AND_MEAN 1
    #define NOMINNMAX
    #include <windows.h>

    #include <fcntl.h>
    #include <conio.h>
    #include <io.h>
    #include <rpc.h>
    #include <sysinfoapi.h>
    #include <winnt.h>    // #include <windef.h>
    // Basic types
    // #include "minwindef.h"

    // Seriously why. Quit it with the dang macros.
    #undef DrawText
    #undef min
    #undef max
    #undef MIN
    #undef MAX
#endif // linux or _WIN32


// -- stdlib / STL --
#include <algorithm>
#include <atomic>
#include <bit>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <cerrno>
#include <filesystem>
// NOTE: I originally disabled iostream in favour of fmtlib but its still kinda nice for input
// NOTE: Nevermind, iostream is still trash. Very slow to compile and doesn't
// help with non-blocking input
// #include <iostream>
#include <memory>
#include <mutex>
#ifdef __cpp_lib_span
    #include <span>
#endif
#include <string>
#include <string_view>

// TODO: C++ 20 only. We don't use this right now but we can in future
// #include <source_location>
#include <thread>
#include <utility>
#include <vector>

#pragma warning ( disable: 4068, justification : "Unknown pragma is noisy because of different compilers" )
// NOTE: Don't complain about long doubles in device code, we don't translate them
#pragma nv_diag_suppress = 20208


/* NOTE: DO NOT TOUCH the order on these includes, their order is baked by
   dependency resolution order. */
#include "tachyon_compiler_reflection.h"
#include "tachyon_code_helpers.h"
#include "tachyon_reflection.h"


/** -- Vendored Dependencies
 */
// fmtlib
// Causing exceptions on formatting code is just bad. don't do it.
#define FMT_USE_EXCEPTIONS 0

#ifndef TYON_FMTLIB_HEADER_ONLY
    #define TYON_FMTLIB_HEADER_ONLY 1
#endif

// Slow to compile?
#if (TYON_FMTLIB_HEADER_ONLY)
    #define FMT_HEADER_ONLY 1
#endif

// #define FMT_USE_CONSTEXPR 1
// #define FMT_USE_CONSTEVAL 0
// #define FMT_ENFORCE_COMPILE_STRING 1
// #define FMT_DISABLE_CONSTEVAL 1

// NOTE: Causing trouble under CUDA compiler currently
#define TYON_FMT_UNICODE_OFF 1
#if (REFLECTION_COMPILER_CUDA || TYON_FMT_UNICODE_OFF)
    #define FMT_UNICODE 0
    // NOTE"Unicode not supported on CUDA compiler so can't use FMT_UNICODE"
#endif // REFLECTION_COMPILER_CUDA


#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wreserved-macro-identifier"
#pragma GCC diagnostic ignored "-Wswitch-default"
#pragma clang diagnostic ignored "-Weverything"

#if TYON_REFLECTION_BAZEL_BUILD
    #include "fmt/format.h"
    #include "fmt/color.h"
    #include "fmt/std.h"
#else
    #include "../external/fmt/include/fmt/format.h"
    #include "../external/fmt/include/fmt/color.h"
    #include "../external/fmt/include/fmt/std.h"
#endif
#pragma GCC diagnostic pop

#include "include_tracy.h"

/** -- Project Local --
 * We put all defines here in a namespace not to stop namespace resolution,
 * but rather to allow name conflict resolution.
 * ie, even with `using namespace ray` and `using namespace tyon` you have 2 varients of `Vector3`
 * You can trivially resolve it by doing with `ray::Vector3` or `tyon::Vector3`
 *
 * The other 'tyon' files haven't been updated correctly to work this way so it's being left for now
 */

/** Enable warnings via pragma instead of build system.

    We have to do this below external depencies or it will vommit errors and
    warnings on code we do not control. We can and should investigate errors on
    dependencies too, but this should be done on a case by case basis

    Additionally it is preferable to this this outside of the build system
    because it makes our libraries more portable, and easier to use as 3rd party
    dependencies */
#include "include_warnings.h"

/* NOTE: DO NOT TOUCH the order on these includes, their order is baked by
   dependency resolution order. */
#include "tachyon_library.h"
#include "tachyon_safety.h"
#include "tachyon_containers.h"
#include "tachyon_math.h"
#include "tachyon_threading.h"

/* Primitive containers join here: the monolithic include solves the
 * dependency order. They land after primitive math (in_range_i64)
 * and before the platform/entity includes that consume them. */
#include "tachyon_primitive_containers.h"

/** SECTION: Platform Specific Includes. */
#include "tachyon_platform_common.h"

#if (REFLECTION_PLATFORM_LINUX)
    #include "tachyon_platform_linux.h"
#elif (REFLECTION_PLATFORM_WINDOWS)
    #include "tachyon_platform_windows.h"
#endif // REFLECTION_PLATFORM

#include "tachyon_entity.h"
#include "tachyon_resources.h"
#include "tachyon_internals.h"

#include "tachyon_config.h"
#include "tachyon_assets.h"
#include "tachyon_allocators.h"
#include "tachyon_command.h"
