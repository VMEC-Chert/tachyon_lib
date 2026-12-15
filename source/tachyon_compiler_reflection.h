#pragma once

/* Simple half of reflection, macro defines only. No types, no
 * namespace, no includes. Derived solely from compiler/platform
 * predefined macros (__clang__, __GNUC__, __NVCC__, _MSC_FULL_VER,
 * __gnu_linux__, _WIN32, __APPLE__...).
 *
 * Included BEFORE tachyon_code_helpers.h so code helpers can use
 * REFLECTION_COMPILER_* in its CUDA/trap macros.
 */

#if (__MINGW32__)
    #define REFLECTION_COMPILER_MINGW 1
#else
    #define REFLECTION_COMPILER_MINGW 0
#endif

#if (__clang__)
    #define REFLECTION_COMPILER_CLANG 1
    /* Endian from __BYTE_ORDER__ (GCC/Clang): SO 8978935 approach for
     * these compilers. MSVC has no __BYTE_ORDER__, see Windows block. */
    #if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
        #define REFLECTION_LITTLE_ENDIAN 1
    #else
        #define REFLECTION_LITTLE_ENDIAN 0
    #endif
#else
    #define REFLECTION_COMPILER_CLANG 0
#endif

/* GNUC means "GNU Cextensions" not "GCC". Guarded so clang (which
 * defines __GNUC__) doesn't re-define GCC-ness, and so the endian
 * define below doesn't re-define the clang one. */
#if (__GNUC__ && (!REFLECTION_COMPILER_CLANG))
    #define REFLECTION_COMPILER_GCC 1
    #if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
        #define REFLECTION_LITTLE_ENDIAN 1
    #else
        #define REFLECTION_LITTLE_ENDIAN 0
    #endif
#else
    #define REFLECTION_COMPILER_GCC 0
#endif

#if (__NVCC__)
    #define REFLECTION_COMPILER_CUDA 1
#else
    #define REFLECTION_COMPILER_CUDA 0
#endif

#if (_MSC_FULL_VER)
    #define REFLECTION_COMPILER_MSVC 1
#else
    #define REFLECTION_COMPILER_MSVC 0
#endif

#if (!REFLECTION_COMPILER_GCC && !REFLECTION_COMPILER_CLANG && !REFLECTION_COMPILER_MSVC && !REFLECTION_COMPILER_MINGW && !REFLECTION_COMPILER_CUDA)
    #error "Platform Compiler not supported or detected incorrectly"
#endif

#if defined(__gnu_linux__) || defined(__linux__)
    #define REFLECTION_PLATFORM_LINUX 1
#else
    #define REFLECTION_PLATFORM_LINUX 0
#endif

#if defined(_WIN32)
    #define REFLECTION_PLATFORM_WINDOWS 1
    /* Windows is always little-endian in user-facing code */
    #define REFLECTION_LITTLE_ENDIAN 1
#else
    #define REFLECTION_PLATFORM_WINDOWS 0
#endif

#if defined(__APPLE__) && defined(__MACH__)
    #define REFLECTION_PLATFORM_MAC 1
#else
    #define REFLECTION_PLATFORM_MAC 0
#endif

#if (!REFLECTION_PLATFORM_LINUX && !REFLECTION_PLATFORM_WINDOWS && !REFLECTION_PLATFORM_MAC)
    #error "Platform OS not supported or detected correctly"
#endif
