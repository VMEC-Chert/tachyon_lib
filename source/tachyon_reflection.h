// -- More complex Stuff --

#pragma once

/* Fat half of reflection: constexpr values and more complicated data instead of
 * macros. Simple macros live in tachyon_compiler_reflection.h
 *
 * Included AFTER tachyon_code_helpers.h
 */

#include "tachyon_compiler_reflection.h"

namespace reflection
{

#ifndef TYON_BUILD_GIT_HASH_STRING
        #if TYON_AGGRESSIVE_DEBUGGING
        #error "No git gash provided"
    #endif // TYON_AGGRESSIVE_DEBUGGING
    #define TYON_BUILD_GIT_HASH_STRING "unknown"
#endif // TYON_BUILD_GIT_HASH_STRING

#if (REFLECTION_COMPILER_MINGW)
    constexpr tyon::fstring_view compiler_name = "mingw_gcc";
    constexpr tyon::version compiler_version = {};
#endif // mingw

#if (REFLECTION_COMPILER_CLANG)
    constexpr tyon::version clang_version = { __clang_major__, __clang_minor__, __clang_patchlevel__ };
    constexpr tyon::fstring_view compiler_name = "clang";
    constexpr tyon::version compiler_version = clang_version;

    /* Endian from __BYTE_ORDER__: SO 8978935 approach for GCC/Clang.
     * constexpr per original file. */
    constexpr bool little_endian = (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
#else
    constexpr tyon::version clang_version = {};
#endif // clang

// GNUC means "GNU Cextensions" not "GCC"
#if (REFLECTION_COMPILER_GCC)
    constexpr bool little_endian = (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

    // It's quite tricky to detect true standard GCC but if this is defined we can assume its GCC
    #if (!__GNU_PATCHLEVEL__)
    // MinGW gcc doesn't support extra version granularity
        constexpr tyon::version gcc_version = { __GNUC__ };
    #else
        constexpr tyon::version gcc_version = { __GNUC__, __GNU_MINOR__, __GNU_PATCHLEVEL__};
        constexpr tyon::cstring compiler_name = "gcc";
        constexpr tyon::version compiler_version = gcc_version;
    #endif
#else
    constexpr tyon::version gcc_version = {};
#endif // GCC

// nVIDIA CUDA SDK
#if (REFLECTION_COMPILER_CUDA)
    // Relies on host compiler like clang or gcc. can't override this name
    // constexpr tyon::fstring_view compiler_name = "nvcc";
    // constexpr tyon::version compiler_version = {};
#endif // __NVCC__


// Microsoft Visual C++ Compiler Collection

// Quirk for Clang or CUDA running under MSVC
#if (REFLECTION_COMPILER_MSVC && !REFLECTION_COMPILER_CLANG  && !REFLECTION_COMPILER_CUDA)
    constexpr tyon::fstring_view compiler_name = "msvc";
    constexpr tyon::version compiler_version = { _MSC_FULL_VER, 0, 0 };;
#endif
// Safe, fine under hybrid build environments
#if (REFLECTION_COMPILER_MSVC && !REFLECTION_COMPILER_CLANG)
    constexpr tyon::version msvc_version = { _MSC_FULL_VER, 0, 0 };
#else
    constexpr tyon::version msvc_version = {};
#endif // MSVC

#if (REFLECTION_PLATFORM_LINUX)
    constexpr tyon::fstring_view build_os_name = "linux";
#endif // linux

#if (REFLECTION_PLATFORM_WINDOWS)
    constexpr tyon::fstring_view build_os_name = "windows";
    // Windows is always little-endian in user facing code
    constexpr bool little_endian = true;
#endif // win32

#if (REFLECTION_PLATFORM_MAC)
    constexpr tyon::fstring_view build_os_name = "mac_os";
#endif // Apple/Mac

    constexpr bool compiler_gcc =  REFLECTION_COMPILER_GCC;
    constexpr bool compiler_clang = REFLECTION_COMPILER_CLANG;
    constexpr bool compiler_msvc = REFLECTION_COMPILER_MSVC;

    constexpr bool platform_linux = REFLECTION_PLATFORM_LINUX;
    constexpr bool platform_mac = REFLECTION_PLATFORM_MAC;

    constexpr tyon::fstring_view build_git_hash_string = TYON_BUILD_GIT_HASH_STRING;
    // TODO: Fill in hex part
    constexpr tyon::version build_version = { 0, 1, 0  };
}


/// Call a member function pointer, this is insane to remember, don't do it manually.
/// Use this macro or std::invoke
#define INVOKE_MEMBER(object, function, ...) ((object).*(function))(__VA_ARGS__)
