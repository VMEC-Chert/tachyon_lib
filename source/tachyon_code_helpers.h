#pragma once

#ifndef M_PI
    #define M_PI 3.14159265358979323846
    #define M_PI_2 1.57079632679489661923 // pi/2
#endif // M_PI

/**
   -- Code Helper Section --
   These are a collection of macros that provide code search hints, build system
   hints, and stub helper macros like stubs.
*/

// Markup / Sanity Functions


/* Compiler reflection (macros only) is FIRST so the CUDA/trap macros
 * below can use REFLECTION_COMPILER_*. Do not move this include. */
#include "tachyon_compiler_reflection.h"

/** Trailing-return syntax helper PROC name( ...args ) -> return_type */
#define PROC auto
/** Non-Trailing return syntax helper */
#define FUNCTION

/** NOTE: Constexpr is helpful for marking code as CUDA compatible.

    It also solves issues with templates and One Definition Rule ODR. It's fine
    to have constexpr on a function that is never constexpr.

    NOTE: These live in code_helpers.h (not tachyon_library.h) so the
    primitive headers (tachyon_primitive_math.h etc.) can use them without
    dragging in the rest of the library. */
#if REFLECTION_COMPILER_CUDA
    #define TYON_CUDA_DEVICE __device__
    #define TYON_CUDA_HOST  __host__
    #define TYON_CUDA_SHARED  __device__ __host__
    #define TYON_CUDA_KERNEL __global__
#else
    #define TYON_CUDA_DEVICE
    #define TYON_CUDA_HOST
    #define TYON_CUDA_SHARED
    #define TYON_CUDA_KERNEL
#endif

// States a forward declaration
#define FORWARD
#define FORWARD_FUNCTION
#define FORWARD_CLASS class
#define FORWARD_STRUCT struct
// States a function should be pure
#define PURE  = 0
#define PURE_FUNCTION
// States a class is intended to be inheritable
// #define BASE
// #define BASE_FUNCTION
// States a constructor declaration or definition
#define CONSTRUCTOR
// States a destructor declaration or definition
#define DESTRUCTOR
// States a move constructor declaration or definition
#define MOVE_CONSTRUCTOR
// States a move constructor declaration or definition
#define COPY_CONSTRUCTOR
/// Defines a copy-assignment specific equals operator (=)
#define COPY_ASSIGNMENT
// States a conversion function, essentially typecasting
#define CONVERSION
// Member variable immediately evaluated at compile time
#define IMMEDIATE static constexpr

// States a class or structis being inherited
#define INHERIT
// States the following code containers members
#define MEMBERS

// Marks a fold expression
/// Accumulate onto variable a given template pack/varadic using an operator
#define FOLD
#define FOLD_ACCUMULATE(pack, variable, op) ((#variable #op #pack), ...)


// Will break the Unreal Header Tool if defined
// (It's parsing system is particularly basic and will misinterpret tokens)
#ifndef __UNREAL__
// #define ABSTRACT
#define ABSTRACT_CLASS class
#define DECLARE_CLASS class
#define PURE_VIRTUAL
#endif

// No Operation empty statements, can silence warnings or be used as breakpoints
#define NOP asm("nop")
// Empty macros, can pad declarations for tools
#define NODECLARE
#define NODEC

namespace tyon
{

// -- Redirectable typedefs --
using fint8   = int8_t;
using fint16  = int16_t;
using fint32  = int32_t;
using fint64  = int64_t;

using fuint8  = uint8_t;
using fuint16 = uint16_t;
using fuint32 = uint32_t;
using fuint64 = uint64_t;

using i8   = int8_t;
using i16  = int16_t;
using i32  = int32_t;
using i64  = int64_t;

using u8  = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
// struct u40 { u8 d[5]; };
using u64 = uint64_t;
// struct u128 { u64 d[2]; };
// struct u256 { u64 d[4]; };
// struct u512 { u64 d[8]; };
// struct u1024 { u64 d[16]; };
// struct u2048 { u64 d[32]; };
// struct u4096 { u64 d[64]; };

// Fixed width floats only supported
using f32 = float;
using f64 = double;

using byte = u8;
using fbyte = u8;
using usize = u64;
using isize = i64;

// String types
using fstring = std::basic_string<char>;
using fstring_view = std::basic_string_view<char>;
using cstring = const char*;
using fpath = std::filesystem::path;

struct version
{
    u32 major = 0;
    u32 minor = 0;
    u32 patch = 0;
    u8 vcs_hash[40] = {};
};

// TYON_BREAK should be valid in release builds
#define TYON_SIGTRAP 5

#if TYON_HELPER_STANDALONE
#if (REFLECTION_COMPILER_CLANG)
    #define FORCEINLINE __attribute__((always_inline))
    #define TYON_FORCEINLINE __attribute__((always_inline))
    #define TYON_BREAK() __builtin_debugtrap();
    #define TYON_PREFETCH_CACHELINE( address ) __builtin_prefetch( address );
#elif (REFLECTION_COMPILER_GCC)
    #define FORCEINLINE __attribute__((always_inline))
    #define TYON_FORCEINLINE __attribute__((always_inline))
    #define TYON_BREAK() raise(TYON_SIGTRAP);
    #define TYON_PREFETCH_CACHELINE( address ) __builtin_prefetch( address );

#elif (REFLECTION_COMPILER_MSVC)
    #define FORCEINLINE __forceinline
    #define TYON_FORCEINLINE __forceinline
    #define TYON_BREAK() __debugbreak();
    #define TYON_PREFETCH_CACHELINE( address ) PrefetchCacheLine( PF_TEMPORAL_LEVEL_1, (address) );
#else
    #define FORCEINLINE
    #define TYON_FORCEINLINE
    #define TYON_BREAK() raise(TYON_SIGTRAP);
    #define TYON_PREFETCH_CACHELINE( address ) ERROR_PREFETCH_NOT_DEFINED
#endif // compiler

#if REFLECTION_COMPILER_CUDA
    #define VMEC_CUDA_SHARED __device__ __host__
    #define VMEC_CUDA_KERNEL __global__
#else
    #define VMEC_CUDA_SHARED
    #define VMEC_CUDA_KERNEL
#endif
#endif // TYON_HELPER_STANDALONE

/* Primitive assertion macros for pre-init code, where ERROR_GUARD
 * (tachyon_library.h, needs logging) is unavailable. GOOD = must hold,
 * BAD = must not hold. TYON_BREAK() is defined above under
 * TYON_HELPER_STANDALONE; per-compiler debug traps are the reflection
 * macros' home, so this file just forwards to TYON_BREAK() when
 * available and installs a trapping fallback otherwise (standalone
 * probe TUs that don't define TYON_HELPER_STANDALONE). */
#ifndef TYON_BREAK
    #define TYON_BREAK() __builtin_trap();
#endif
#ifndef TYON_PRIMITIVE_POSIT_GOOD
#define TYON_PRIMITIVE_POSIT_GOOD( condition, message ) if (!(condition)) { TYON_BREAK(); }
#define TYON_PRIMITIVE_POSIT_BAD( condition, message )  if ((condition))  { TYON_BREAK(); }
#endif

#if defined(__cpp_consteval) && __cpp_consteval >= 201811L
    #define TYON_COMPILED_PROC consteval
#elif (__cplusplus >= 201103L) // >= C++ 11
    #define TYON_COMPILED_PROC constexpr
#else
    #define TYON_COMPILED_PROC
#endif // defined(__cpp_consteval) && __cpp_consteval >= 201811L


/// Call a member function pointer, this is insane to remember, don't do it manually.
/// Use this macro or std::invoke
#define INVOKE_MEMBER(object, function, ...) ((object).*(function))(__VA_ARGS__)

// Macro Concatonation, very helpful for identifier building
#define TYON_CONCAT_IMPL( x, y ) x##y
#define TYON_CONCAT( x, y ) TYON_CONCAT_IMPL( x, y )

/** Stupid helper to prevent type deduction. Was defined in tachyon_library.h
 *  after namespace tyon closed (global scope) -- moved here with the CUDA
 *  macros so primitive dependencies stay in code_helpers.h only. */
template <typename T> struct explicit_t { using type = T; };


}
// -- End of Code Helpers
// *************************
