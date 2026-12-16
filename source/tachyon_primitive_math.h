#pragma once

/* Minimal-dependency math: scalar helpers that need nothing beyond
 * tachyon_code_helpers.h plus <cstdint> / <cmath> / <limits>. Stays
 * includable in any order after code_helpers (pre-init / bootstrap
 * path: no g_allocator, no logging, no library_context_init).
 *
 * tachyon_math.h includes THIS header; the moved functions live here
 * only (no duplication). Keep this header in sync with the analysis:
 *   all minimal-dependency math goes to primitive math.
 */

#include "tachyon_code_helpers.h"

#include <cmath>
#include <cstdint>
#include <limits>

namespace tyon
{

/** Forward declaration of the range predicate. Naming the second
 *  template parameter is what the FORWARD marker documents: T2 picks
 *  the type min/max are compared as (default T2 = T1 below). */
FORWARD template <typename T1, typename T2 = T1> TYON_CUDA_SHARED constexpr
PROC in_range( T1 value, typename explicit_t<T2>::type min, typename explicit_t<T2>::type max ) -> bool;

// ---- shared scalar helpers (moved from tachyon_math.h) ----

// ---- general functions (std::sqrt/pow/exp/log/erf go through <cmath> only) ----

// NOTE: Minimal-dependency general functions (std::sqrt/pow/exp/log/erf go
// through <cmath> only). Moved from tachyon_math.h general-functions block,
// which now just includes this header.

template <typename T>
TYON_CUDA_SHARED inline
PROC square_root( const T x ) -> T
{   return std::sqrt( x ); }

template <typename T>
TYON_CUDA_SHARED inline
PROC power( const T base, const T exponent ) -> T
{   return std::pow( base, exponent ); }

template <typename T>
TYON_CUDA_SHARED inline
PROC exponential( const T exponent ) -> T
{   return std::exp( exponent ); }

template <typename T>
TYON_CUDA_SHARED inline
PROC natural_logarithm( const T x ) -> T
{   return std::log( x ); }

template <typename T>
TYON_CUDA_SHARED inline
PROC error_function( const T a ) -> T
{   return std::erf( a ); }

template <typename T>
TYON_CUDA_SHARED inline
PROC norm_gaussian_cdf( const T mean, const T x, const T standard_deviation ) -> T
{
    T z = (x - mean) / (standard_deviation * std::sqrt( static_cast<T>( 2.0 ) ));
    return static_cast<T>( 0.5 ) * (static_cast<T>( 1.0 ) + std::erf( z ));
}

// ---- utility functions (moved from tachyon_math.h) ----

// NOTE: to_radians/to_degrees/lerp/clamp_range/smooth_step/round_down/
// round_up/round_normal/fraction/remap/smooth_ramp/swap_pair moved from the
// tachyon_math.h utility-functions block, which now just includes this
// header.

// ---- angle conversion, lerp, clamp, smooth step ----

/** Degrees -> radians (M_PI comes from tachyon_code_helpers.h). */
TYON_CUDA_SHARED inline
PROC to_radians( const f32 degrees ) -> f32
{   return (degrees * M_PI) / 180.0f; }

/** Radians -> degrees. */
TYON_CUDA_SHARED inline
PROC to_degrees( const f32 radians ) -> f32
{   return radians * (180.0f / M_PI); }

template <typename T>
TYON_CUDA_SHARED inline
PROC lerp( const T a, const T b, const f32 t ) -> T
{   return a + t * (b - a); }

/** Clamp `a` into [edge0, edge1]. NOTE: inverted edges clamp toward edge1. */
TYON_CUDA_SHARED inline
PROC clamp_range( const f32 edge0, const f32 edge1, const f32 a ) -> f32
{
    if (a < edge0) { return edge0; }
    if (a > edge1) { return edge1; }
    return a;
}

TYON_CUDA_SHARED inline
PROC smooth_step( const f32 edge0, const f32 edge1, const f32 t ) -> f32
{
    f32 x = clamp_range( 0.0f, 1.0f, ((t - edge0) / (edge1 * edge0)) );
    return x * x * (3.0f - 2.0f * x);
}

// ---- rounding / fraction / remap ----

TYON_CUDA_SHARED inline
PROC round_down( const f32 a ) -> f32
{   return std::floorf( a ); }

TYON_CUDA_SHARED inline
PROC round_up( const f32 a ) -> f32
{   return std::ceilf( a ); }

TYON_CUDA_SHARED inline
PROC round_normal( const f32 a ) -> f32
{   return std::roundf( a ); }

TYON_CUDA_SHARED inline
PROC fraction( const f32 a ) -> f32
{
    f32 integer_part;
    return std::modff( a, &integer_part );
}

TYON_CUDA_SHARED inline
PROC remap( const f32 start0, const f32 end0, const f32 start1, const f32 end1,
            const f32 value ) -> f32
{
    f32 t = (value - start0) / (end0 - start0);
    return start1 + ((end1 - start1) * t);
}

TYON_CUDA_SHARED inline
PROC smooth_ramp( const f32 amplitude, const f32 exponent, const f32 x,
                  const f32 x0, const f32 range ) -> f32
{
    f32 sign_range = 1.0f;

    if (range < 0.0f)
    {
        sign_range = -1.0f;
    }

    if ((sign_range * x) > (sign_range * (range + x0)))
    {
        return amplitude;
    }
    else if ((sign_range * x) < (sign_range * x0))
    {
        return 0.0f;
    }
    else
    {
        return amplitude / (1.0f + power( (x - x0) / (range - (x - x0)), -exponent ));
    }
}

// ---- swap ----

template <typename T>
TYON_CUDA_SHARED inline
PROC swap_pair( T& a, T& b ) -> void
{
    T temp = b;
    b = a;
    a = temp;
}

// ---- absolute ----

/** Absolute value, type-safe (avoids std::abs truncation/casting traps).
 *
 * NOTE: specialization has the property that it does not do implicit type
 * conversion -- only the exact overload can ever be called.
 *
 * Generic version uses long double (fabsl). CUDA does not support fabsl,
 * long doubles are rarely used anyway. */
template <typename t_numberic>
TYON_CUDA_SHARED inline
PROC absolute( const t_numberic arg ) -> t_numberic
{   return fabsl( arg ); }

template <>
TYON_CUDA_SHARED inline
PROC absolute<f32>( const f32 arg ) -> f32
{   return fabsf( arg ); }

template <>
TYON_CUDA_SHARED inline
PROC absolute<f64>( const f64 arg ) -> f64
{   return fabs( arg ); }

/* NOTE: Do not define absolute for an unsigned integer. */

template <>
TYON_CUDA_SHARED inline
PROC absolute<i8>( const i8 arg ) -> i8
{   return static_cast<i8>( abs( arg ) ); }

template <>
TYON_CUDA_SHARED inline
PROC absolute<i16>( const i16 arg ) -> i16
{   return static_cast<i16>( abs( arg ) ); }

template <>
TYON_CUDA_SHARED inline
PROC absolute<i32>( const i32 arg ) -> i32
{   return abs( arg ); }

template <>
TYON_CUDA_SHARED inline
PROC absolute<i64>( const i64 arg ) -> i64
{   return llabs( arg ); }

// ---- deterministic narrow clamps ----

/** Clamp `arg` into the range of a u32, used for deterministic casting.

    NOTE: This is not guaranteed to give your algorithms correct behaviour,
    it is just *deterministic* behaviour. It is never undefined behaviour to
    use this function and all values will map to a consistent value. */
constexpr TYON_CUDA_SHARED
PROC clamp_u32( i64 arg ) -> u32
{
    i64 low_clamp = (arg > 0 ? arg : 0);
    i64 type_max = UINT32_MAX;
    i64 high_low_clamp = (low_clamp < type_max ? low_clamp : type_max);
    return static_cast<u32>( high_low_clamp );
}

constexpr TYON_CUDA_SHARED
PROC clamp_u32( u64 arg ) -> u32
{
    u64 low_clamp = (arg > 0 ? arg : 0);
    u64 type_max = UINT32_MAX;
    u64 high_low_clamp = (low_clamp < type_max ? low_clamp : type_max);
    return static_cast<u32>( high_low_clamp );
}

constexpr TYON_CUDA_SHARED
PROC clamp_u64( i64 arg ) -> u64
{
    i64 low_clamp = (arg > 0 ? arg : 0);
    i64 type_max = INT64_MAX;
    i64 high_low_clamp = (low_clamp < type_max ? low_clamp : type_max);
    return static_cast<u64>( high_low_clamp );
}

/** Clamp `arg` into the range of an i32, used for deterministic casting.
 *  NOTE: only meaningful for i64 input. */
constexpr TYON_CUDA_SHARED
PROC clamp_i32( u32 arg ) -> i32
{
    // Unsigned can never be negative, don't need a low clamp.
    u32 type_max = INT32_MAX;
    u32 high_low_clamp = (arg < type_max ? arg : type_max);
    return static_cast<i32>( high_low_clamp );
}

constexpr TYON_CUDA_SHARED
PROC clamp_i32( i64 arg ) -> i32
{
    i64 type_max = INT32_MAX;
    i64 high_low_clamp = (arg < type_max ? arg : type_max);
    return static_cast<i32>( high_low_clamp );
}

/** Clamp `arg` into the range of an i64, used for deterministic casting.
 *  NOTE: only meaningful for u64 input. */
constexpr TYON_CUDA_SHARED
PROC clamp_i64( u64 arg ) -> i64
{
    u64 type_max = INT64_MAX;
    u64 high_low_clamp = (arg < type_max ? arg : type_max);
    return static_cast<i64>( high_low_clamp );
}

// ---- range predicates (moved from tachyon_math.h) ----

/** Inclusive range check: min <= value <= max. */
template <typename T1, typename T2>
TYON_CUDA_SHARED constexpr
PROC in_range( T1 value,
               typename explicit_t<T2>::type min,
               typename explicit_t<T2>::type max ) -> bool
{   return (value >= min && value <= max); }

template <typename T1, typename T2 = T1>
TYON_CUDA_SHARED constexpr
PROC in_range_exclusive( T1 value,
                         typename explicit_t<T2>::type min,
                         typename explicit_t<T2>::type max ) -> bool
{   return (value > min && value < max); }

/** Out-of-range check: value < min || value > max. */
template <typename T1, typename T2 = T1>
TYON_CUDA_SHARED constexpr
PROC out_range( T1 value,
                typename explicit_t<T2>::type min,
                typename explicit_t<T2>::type max ) -> bool
{   return (value < min || value > max); }

/* NOTE: The non-template i64/f32/f64 overloads below exist so the
 * debugger can resolve them without template instantiation (templates
 * don't really exist in the executable). They delegate to the generic
 * templates above -- single source of truth, no duplicated bodies. */

/** Inclusive. */
TYON_CUDA_SHARED constexpr
PROC in_range_i64( i64 value, i64 min, i64 max ) -> bool
{   return in_range( value, min, max ); }

/** Clamp `a1` into [edge0, edge1]. */
constexpr TYON_CUDA_SHARED
PROC clamp_range_i64( i64 edge0, i64 edge1, i64 a1 ) -> i64
{
    using T = i64;
    T low_clamp = (a1 > edge0 ? a1 : edge0 );
    T high_low_clamp = (low_clamp < edge1 ? low_clamp : edge1);
    return high_low_clamp;
}

TYON_CUDA_SHARED constexpr
PROC in_range_exclusive_i64( i64 value, i64 min, i64 max ) -> bool
{   return in_range_exclusive( value, min, max ); }

/** Inclusive. */
TYON_CUDA_SHARED constexpr
PROC in_range_f32( f32 value, f32 min, f32 max ) -> bool
{   return in_range( value, min, max ); }

TYON_CUDA_SHARED constexpr
PROC in_range_exclusive_f32( f32 value, f32 min, f32 max ) -> bool
{   return in_range_exclusive( value, min, max ); }

/** Inclusive. */
TYON_CUDA_SHARED constexpr
PROC in_range_f64( f64 value, f64 min, f64 max ) -> bool
{   return in_range( value, min, max ); }

TYON_CUDA_SHARED constexpr
PROC in_range_exclusive_f64( f64 value, f64 min, f64 max ) -> bool
{   return in_range_exclusive( value, min, max ); }

/** True if two values are within tolerance (uses `absolute`). */
template <typename T>
constexpr
PROC approximate_identity( T v1, T v2, T tolerance ) -> bool
{   return absolute<T>( v1 - v2 ) < tolerance; }

template <typename T>
constexpr
PROC near_zero( T value, T tolerance ) -> bool
{   return absolute<T>( value ) < tolerance; }

// ---- minimum / maximum ----

/** NOTE: This template replaces multiple minimum functions. */
template <typename T>
TYON_CUDA_SHARED constexpr inline
PROC minimum( const T a, const T b ) -> T
{   if (a < b) { return a; }
    return b;
}

/** NOTE: This template replaces multiple maximum functions. */
template <typename T>
TYON_CUDA_SHARED constexpr inline
PROC maximum( const T a, const T b ) -> T
{   if (a > b) { return a; }
    return b;
}

// ---- primitive-only helpers ----

inline constexpr
PROC integer_min( i64 a_value, i64 b_value ) -> i64
{   return (a_value < b_value) ? a_value : b_value; }

inline constexpr
PROC integer_max( i64 a_value, i64 b_value ) -> i64
{   return (a_value > b_value) ? a_value : b_value; }

inline constexpr
PROC integer_clamp( i64 value, i64 minimum, i64 maximum ) -> i64
{
    i64 clamped = integer_min( integer_max( value, minimum ), maximum );
    return clamped;
}

inline constexpr
PROC align_up( isize value, isize alignment ) -> isize
{
    isize remainder = value % alignment;
    bool aligned = (remainder == 0);
    if (aligned) { return value; }
    return value + (alignment - remainder);
}

inline constexpr
PROC pointer_in_range( const void* pointer, const void* begin, const void* end ) -> bool
{   return (pointer >= begin) && (pointer < end); }

// ### Vector-2 ###
// ################
// Structs
struct v2_f32
{
    f32 x;
    f32 y;

    TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32();
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32( f32 arg );
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32( f32 x, f32 y);
};

// Constructors
TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32::v2_f32() : x(0.0f), y(0.0f) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32::v2_f32( f32 arg) : x(arg), y(arg) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v2_f32::v2_f32( f32 x_, f32 y_) : x(x_), y(y_) {}

// Operators
// Addition
TYON_CUDA_SHARED inline PROC operator+(const v2_f32 v0, const v2_f32 v1)
{
    return v2_f32( v0.x + v1.x, v0.y + v1.y );
}

// Subtraction
TYON_CUDA_SHARED inline PROC operator-(const v2_f32 v0, const v2_f32 v1)
{
    return v2_f32( v0.x - v1.x, v0.y - v1.y );
}

// Multiplication
TYON_CUDA_SHARED inline PROC operator*(const v2_f32 v0, const v2_f32 v1)
{
    return v2_f32( v0.x * v1.x, v0.y * v1.y );
}

TYON_CUDA_SHARED inline PROC operator*(const v2_f32 v, const f32 s)
{
    return v2_f32( v.x * s, v.y * s );
}

TYON_CUDA_SHARED inline PROC operator*(const f32 s, const v2_f32 v)
{
    return v2_f32( v.x * s, v.y * s );
}

// Division
TYON_CUDA_SHARED inline PROC operator/(const v2_f32 v0, const v2_f32 v1)
{
    return v2_f32( v0.x / v1.x, v0.y / v1.y );
}

TYON_CUDA_SHARED inline PROC operator/(const v2_f32 v, const f32 s)
{
    return v2_f32( v.x / s, v.y / s );
}

TYON_CUDA_SHARED inline PROC operator/(const f32 s, const v2_f32 v)
{
    return v2_f32( s / v.x, s / v.y );
}

// Compound
TYON_CUDA_SHARED constexpr PROC operator+=(v2_f32& v0, const v2_f32 v1)
{
    return v0 = v2_f32( v0.x + v1.x, v0.y + v1.y );
}

TYON_CUDA_SHARED constexpr PROC operator-=(v2_f32& v0, const v2_f32 v1)
{
    return v0 = v2_f32( v0.x - v1.x, v0.y - v1.y );
}

TYON_CUDA_SHARED constexpr PROC operator*=(v2_f32& v0, const v2_f32 v1)
{
    return v0 = v2_f32( v0.x * v1.x, v0.y * v1.y );
}

TYON_CUDA_SHARED constexpr PROC operator/=(v2_f32& v0, const v2_f32 v1)
{
    return v0 = v2_f32( v0.x / v1.x, v0.y / v1.y );
}

// Inversion
TYON_CUDA_SHARED constexpr PROC operator-(const v2_f32 v)
{
    return v2_f32( -v.x, -v.y );
}

// Functions
TYON_CUDA_SHARED inline PROC vector_dot(const v2_f32 v0, const v2_f32 v1)
{
    return (v0.x * v1.x) + (v0.y * v1.y);
}

TYON_CUDA_SHARED inline PROC angle_radians(const v2_f32 v0, const v2_f32 v1)
{
    return std::acosf(vector_dot(v0, v1));
}

TYON_CUDA_SHARED inline PROC vector_normalize(const v2_f32 v)
{
    return v / std::sqrtf( v.x*v.x + v.y*v.y );
}

TYON_CUDA_SHARED inline PROC vector_reflect(const v2_f32 d, const v2_f32 n)
{
    return (d - (2.0f * n * vector_dot(d, n)));
}

TYON_CUDA_SHARED inline PROC vector_refract(const v2_f32 d, const v2_f32 n, const f32 eta_0, const f32 eta_1)
{
        f32 cos_theta_i = vector_dot(d, n);
        f32 eta_relative = eta_0 / eta_1;
        f32 sin2_theta_t = eta_relative * eta_relative * (1.0f - cos_theta_i * cos_theta_i);
        return (eta_relative * cos_theta_i - std::sqrtf(1.0f - sin2_theta_t)) * n - eta_relative * d;
}

TYON_CUDA_SHARED inline PROC vector_project(const v2_f32 v0, const v2_f32 v1)
{
    return (vector_dot(v0, v1) * v1) / vector_dot(v1, v1);
}

TYON_CUDA_SHARED inline PROC v_barycentric(const v2_f32 p0, const v2_f32 p1, const v2_f32 p2, const v2_f32 barycentric_coordinates)
{
    return p0 * barycentric_coordinates.x + p1 * barycentric_coordinates.y + p2 * (1.0f - barycentric_coordinates.x - barycentric_coordinates.y);
}

TYON_CUDA_SHARED inline PROC vector_length(const v2_f32 v)
{
    return std::sqrtf( v.x*v.x + v.y*v.y );
}

TYON_CUDA_SHARED inline PROC vector_length2(const v2_f32 v)
{
    return ( v.x*v.x + v.y*v.y );
}

TYON_CUDA_SHARED inline PROC vector_distance(const v2_f32 v0, const v2_f32 v1)
{
    return vector_length(v0 - v1);
}

TYON_CUDA_SHARED inline PROC vector_distance2(const v2_f32 v0, const v2_f32 v1)
{
    return vector_length2(v0 - v1);
}



// ### Vector-3 ###
// ################
// Structs
struct v3_f32
{
    f32 x;
    f32 y;
    f32 z;

    TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32();
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32( f32 arg );
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32( f32 x, f32 y, f32 z );

    TYON_CUDA_SHARED constexpr PROC xy() -> v2_f32 { return { x, y }; }
    TYON_CUDA_SHARED constexpr PROC yz() -> v2_f32 { return { y, z }; }
};

// Constructors
TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32::v3_f32() : x(0.0f), y(0.0f), z(0.0f) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32::v3_f32( f32 arg) : x(arg), y(arg), z(arg) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v3_f32::v3_f32( f32 x, f32 y, f32 z) : x(x), y(y), z(z) {}

    // Forward Right-Up (FRU) xyz Unreal Engine
    constexpr PROC world_up() -> v3_f32 {      return { 0.0, 0.0, 1.0 }; }
    constexpr PROC world_forward() -> v3_f32 {  return { 1.0, 0.0, 0.0 }; }
    constexpr PROC world_right() -> v3_f32 {    return { 0.0, 1.0, 0.0 }; }
    constexpr PROC world_down() -> v3_f32 {     return { 0.0, 0.0,-1.0 }; }
    constexpr PROC world_backward() -> v3_f32 { return {-1.0, 0.0, 0.0 }; }
    constexpr PROC world_left() -> v3_f32 {     return { 0.0,-1.0, 0.0 }; }

    constexpr PROC screen_up() -> v3_f32 {       return world_up(); }
    constexpr PROC screen_forward() -> v3_f32 {  return world_forward(); }
    constexpr PROC screen_right() -> v3_f32 {    return world_right(); }
    constexpr PROC screen_down() -> v3_f32 {     return world_down(); }
    constexpr PROC screen_backward() -> v3_f32 { return world_backward(); }
    constexpr PROC screen_left() -> v3_f32 {     return world_left(); }

// Operators
// Addition
TYON_CUDA_SHARED inline PROC operator+(const v3_f32 v0, const v3_f32 v1)
{
    return v3_f32( v0.x + v1.x, v0.y + v1.y, v0.z + v1.z );
}

// Subtraction
TYON_CUDA_SHARED inline PROC operator-(const v3_f32 v0, const v3_f32 v1)
{
    return v3_f32( v0.x - v1.x, v0.y - v1.y, v0.z - v1.z );
}

// Multiplication
TYON_CUDA_SHARED inline PROC operator*(const v3_f32 v0, const v3_f32 v1)
{
    return v3_f32( v0.x * v1.x, v0.y * v1.y, v0.z * v1.z );
}

TYON_CUDA_SHARED inline PROC operator*(const v3_f32 v, const f32 s)
{
    return v3_f32( v.x * s, v.y * s, v.z * s );
}

TYON_CUDA_SHARED inline PROC operator*(const f32 s, const v3_f32 v)
{
    return v3_f32( v.x * s, v.y * s, v.z * s );
}

// Division
TYON_CUDA_SHARED inline PROC operator/(const v3_f32 v0, const v3_f32 v1)
{
    return v3_f32( v0.x / v1.x, v0.y / v1.y, v0.z / v1.z );
}

TYON_CUDA_SHARED inline PROC operator/(const v3_f32 v, const f32 s)
{
    return v3_f32( v.x / s, v.y / s, v.z / s );
}

TYON_CUDA_SHARED inline PROC operator/(const f32 s, const v3_f32 v)
{
    return v3_f32( s / v.x, s / v.y, s / v.z );
}

// Compound
TYON_CUDA_SHARED inline PROC operator+=(v3_f32& v0, const v3_f32 v1)
{
    return v0 = v3_f32( v0.x + v1.x, v0.y + v1.y, v0.z + v1.z );
}

TYON_CUDA_SHARED inline PROC operator-=(v3_f32& v0, const v3_f32 v1)
{
    return v0 = v3_f32( v0.x - v1.x, v0.y - v1.y, v0.z - v1.z );
}

TYON_CUDA_SHARED inline PROC operator*=(v3_f32& v0, const v3_f32 v1)
{
    return v0 = v3_f32( v0.x * v1.x, v0.y * v1.y, v0.z * v1.z );
}

TYON_CUDA_SHARED inline PROC operator/=(v3_f32& v0, const v3_f32 v1)
{
    return v0 = v3_f32( v0.x / v1.x, v0.y / v1.y, v0.z / v1.z );
}

// Inversion
TYON_CUDA_SHARED inline PROC operator-(const v3_f32 v)
{
    return v3_f32( -v.x, -v.y, -v.z );
}

// Functions
TYON_CUDA_SHARED inline PROC vector_dot(const v3_f32 v0, const v3_f32 v1)
{
    return (v0.x * v1.x) + (v0.y * v1.y) + (v0.z * v1.z);
}

TYON_CUDA_SHARED inline PROC vector_cross(const v3_f32 v0, const v3_f32 v1)
{
    return v3_f32( v0.y*v1.z - v0.z*v1.y , v0.z*v1.x - v0.x*v1.z , v0.x*v1.y - v0.y*v1.x );
}

TYON_CUDA_SHARED inline PROC angle_radians(const v3_f32 v0, const v3_f32 v1)
{
    return std::acosf(vector_dot(v0, v1));
}

TYON_CUDA_SHARED inline PROC vector_normalize(const v3_f32 v)
{
    return v / std::sqrtf( v.x*v.x + v.y*v.y + v.z*v.z );
}

TYON_CUDA_SHARED inline PROC vector_reflect(const v3_f32 d, const v3_f32 n)
{
    return (d - (2.0f * n * vector_dot(d, n)));
}

TYON_CUDA_SHARED inline PROC vector_refract(const v3_f32 d, const v3_f32 n, const f32 eta_0, const f32 eta_1)
{
        f32 cos_theta_i = vector_dot(d, n);
        f32 eta_relative = eta_0 / eta_1;
        f32 sin2_theta_t = eta_relative * eta_relative * (1.0f - cos_theta_i * cos_theta_i);
        return (eta_relative * cos_theta_i - std::sqrtf(1.0f - sin2_theta_t)) * n - eta_relative * d;
}

TYON_CUDA_SHARED inline PROC vector_project(const v3_f32 v0, const v3_f32 v1)
{
    return (vector_dot(v0, v1) * v1) / vector_dot(v1, v1);
}

TYON_CUDA_SHARED inline PROC v_barycentric(const v3_f32 p0, const v3_f32 p1, const v3_f32 p2, const v2_f32 barycentric_coordinates)
{
    return p0 * barycentric_coordinates.x + p1 * barycentric_coordinates.y + p2 * (1.0f - barycentric_coordinates.x - barycentric_coordinates.y);
}

TYON_CUDA_SHARED inline PROC vector_length(const v3_f32 v)
{
    return std::sqrtf( v.x*v.x + v.y*v.y + v.z*v.z );
}

TYON_CUDA_SHARED inline PROC vector_length2(const v3_f32 v)
{
    return ( v.x*v.x + v.y*v.y + v.z*v.z);
}

TYON_CUDA_SHARED inline PROC vector_distance(const v3_f32 v0, const v3_f32 v1)
{
    return vector_length(v0 - v1);
}

TYON_CUDA_SHARED inline PROC vector_distance2(const v3_f32 v0, const v3_f32 v1)
{
    return vector_length2(v0 - v1);
}



// ################
// ### Vector-4 ###
// ################
// Structs
struct v4_f32
{
    f32 x;
    f32 y;
    f32 z;
    f32 w;

    TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32();
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32( f32 arg );
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32( f32 x, f32 y, f32 z, f32 w);
    TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32( v3_f32 a, f32 w_ );
    TYON_CUDA_SHARED constexpr PROC xyz() -> v3_f32 { return { x, y, z }; }
    TYON_CUDA_SHARED constexpr PROC xy() -> v2_f32 { return { x, y }; }
    TYON_CUDA_SHARED constexpr PROC yz() -> v2_f32 { return { y, z }; }
    TYON_CUDA_SHARED constexpr PROC zw() -> v2_f32 { return { z, w }; }
};

// Constructors
TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32::v4_f32()
    : x(0.0f), y(0.0f), z(0.0f), w(0.0f) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32::v4_f32( f32 arg )
    : x(arg), y(arg), z(arg) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32::v4_f32( f32 x, f32 y, f32 z, f32 w)
    : x(x), y(y), z(z), w(w) {}
TYON_CUDA_SHARED constexpr CONSTRUCTOR v4_f32::v4_f32( v3_f32 a, f32 w_ )
    : x(a.x), y(a.y), z(a.z), w(w_) {}

// Operators
// Addition
TYON_CUDA_SHARED constexpr PROC operator+(const v4_f32 v0, const v4_f32 v1)
{
    return v4_f32( v0.x + v1.x, v0.y + v1.y, v0.z + v1.z, v0.w + v1.w );
}

// Subtraction
TYON_CUDA_SHARED constexpr PROC operator-(const v4_f32 v0, const v4_f32 v1)
{
    return v4_f32( v0.x - v1.x, v0.y - v1.y, v0.z - v1.z, v0.w - v1.w );
}

// Multiplication
TYON_CUDA_SHARED constexpr PROC operator*(const v4_f32 v0, const v4_f32 v1)
{
    return v4_f32( v0.x * v1.x, v0.y * v1.y, v0.z * v1.z, v0.w * v1.w );
}

TYON_CUDA_SHARED constexpr PROC operator*(const v4_f32 v, const f32 s)
{
    return v4_f32( v.x * s, v.y * s, v.z * s, v.w * s );
}

TYON_CUDA_SHARED constexpr PROC operator*(const f32 s, const v4_f32 v)
{
    return v4_f32( v.x * s, v.y * s, v.z * s, v.w * s );
}

// Division
TYON_CUDA_SHARED constexpr PROC operator/(const v4_f32 v0, const v4_f32 v1)
{
    return v4_f32( v0.x / v1.x, v0.y / v1.y, v0.z / v1.z, v0.w / v1.w );
}

TYON_CUDA_SHARED constexpr PROC operator/(const v4_f32 v, const f32 s)
{
    return v4_f32( v.x / s, v.y / s, v.z / s, v.w / s );
}

TYON_CUDA_SHARED constexpr PROC operator/(const f32 s, const v4_f32 v)
{
    return v4_f32( s / v.x, s / v.y, s / v.z, s / v.w );
}

// Compound
TYON_CUDA_SHARED constexpr PROC operator+=(v4_f32& v0, const v4_f32 v1)
{
    return v0 = v4_f32( v0.x + v1.x, v0.y + v1.y, v0.z + v1.z, v0.w + v1.w );
}

TYON_CUDA_SHARED constexpr PROC operator-=(v4_f32& v0, const v4_f32 v1)
{
    return v0 = v4_f32( v0.x - v1.x, v0.y - v1.y, v0.z - v1.z, v0.w - v1.w );
}

TYON_CUDA_SHARED constexpr PROC operator*=(v4_f32& v0, const v4_f32 v1)
{
    return v0 = v4_f32( v0.x * v1.x, v0.y * v1.y, v0.z * v1.z, v0.w * v1.w );
}

TYON_CUDA_SHARED constexpr PROC operator/=(v4_f32& v0, const v4_f32 v1)
{
    return v0 = v4_f32( v0.x / v1.x, v0.y / v1.y, v0.z / v1.z, v0.w / v1.w );
}

// Inversion
TYON_CUDA_SHARED inline PROC operator-(const v4_f32 v)
{
    return v4_f32( -v.x, -v.y, -v.z, -v.w );
}

// Functions
TYON_CUDA_SHARED inline PROC vector_dot(const v4_f32 v0, const v4_f32 v1)
{
    return (v0.x * v1.x) + (v0.y * v1.y) + (v0.z * v1.z) + (v0.w * v1.w);
}

TYON_CUDA_SHARED inline PROC angle_radians(const v4_f32 v0, const v4_f32 v1)
{
    return std::acosf(vector_dot(v0, v1));
}

TYON_CUDA_SHARED inline PROC vector_normalize(const v4_f32 v)
{
    return v / std::sqrtf( v.x*v.x + v.y*v.y + v.z*v.z + v.w*v.w );
}

TYON_CUDA_SHARED inline PROC vector_reflect(const v4_f32 d, const v4_f32 n)
{
    return (d - (2.0f * n * vector_dot(d, n)));
}

TYON_CUDA_SHARED inline PROC vector_refract(const v4_f32 d, const v4_f32 n, const f32 eta_0, const f32 eta_1)
{
        f32 cos_theta_i = vector_dot(d, n);
        f32 eta_relative = eta_0 / eta_1;
        f32 sin2_theta_t = eta_relative * eta_relative * (1.0f - cos_theta_i * cos_theta_i);
        return (eta_relative * cos_theta_i - std::sqrtf(1.0f - sin2_theta_t)) * n - eta_relative * d;
}

TYON_CUDA_SHARED inline PROC vector_project(const v4_f32 v0, const v4_f32 v1)
{
    return (vector_dot(v0, v1) * v1) / vector_dot(v1, v1);
}

TYON_CUDA_SHARED inline PROC v_barycentric(const v4_f32 p0, const v4_f32 p1, const v4_f32 p2, const v2_f32 barycentric_coordinates)
{
    return p0 * barycentric_coordinates.x + p1 * barycentric_coordinates.y + p2 * (1.0f - barycentric_coordinates.x - barycentric_coordinates.y);
}

TYON_CUDA_SHARED inline PROC vector_length(const v4_f32 v)
{
    return std::sqrtf( v.x*v.x + v.y*v.y + v.z*v.z + v.w*v.w );
}

TYON_CUDA_SHARED inline PROC vector_length2(const v4_f32 v)
{
    return ( v.x*v.x + v.y*v.y + v.z*v.z + v.w*v.w);
}

TYON_CUDA_SHARED inline PROC vector_distance(const v4_f32 v0, const v4_f32 v1)
{
    return vector_length(v0 - v1);
}

TYON_CUDA_SHARED inline PROC vector_distance2(const v4_f32 v0, const v4_f32 v1)
{
    return vector_length2(v0 - v1);
}



// #########################
// NOTE: Utility functions (to_radians/to_degrees/lerp/clamp_range/
// smooth_step/round_down/round_up/round_normal/fraction/remap/
// smooth_ramp/swap_pair) now live in tachyon_primitive_math.h.

// Matrices
struct matrix2_f32
{
    f32 m11; f32 m12;
    f32 m21; f32 m22;

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f32();
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f32( f32 arg );
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f32( f32 m11, f32 m12, f32 m21, f32 m22);
    TYON_CUDA_SHARED explicit constexpr
    CONSTRUCTOR matrix2_f32( f64 arg );
};

struct matrix2_f64
{
    f64 m11; f64 m12;
    f64 m21; f64 m22;

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f64();
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f64( f64 arg );
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix2_f64( f64 m11, f64 m12, f64 m21, f64 m22);
    TYON_CUDA_SHARED explicit constexpr
    CONSTRUCTOR matrix2_f64( f32 arg );
};

struct matrix3_f32
{
    f32 m11; f32 m12; f32 m13;
    f32 m21; f32 m22; f32 m23;
    f32 m31; f32 m32; f32 m33;

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f32();

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f32( f32 arg );

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f32(
        f32 m11, f32 m12, f32 m13,
        f32 m21, f32 m22, f32 m23,
        f32 m31, f32 m32, f32 m33
    );
    TYON_CUDA_SHARED
    explicit constexpr CONSTRUCTOR matrix3_f32( f64 arg );
};

struct matrix3_f64
{
    f64 m11; f64 m12; f64 m13;
    f64 m21; f64 m22; f64 m23;
    f64 m31; f64 m32; f64 m33;

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f64();

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f64( f32 arg );

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix3_f64(
        f32 m11, f32 m12, f32 m13,
        f32 m21, f32 m22, f32 m23,
        f32 m31, f32 m32, f32 m33
    );

    TYON_CUDA_SHARED constexpr explicit
    CONSTRUCTOR matrix3_f64( f64 arg );
};

struct matrix4_f32
{
    f32 m11; f32 m12; f32 m13; f32 m14;
    f32 m21; f32 m22; f32 m23; f32 m24;
    f32 m31; f32 m32; f32 m33; f32 m34;
    f32 m41; f32 m42; f32 m43; f32 m44;


    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix4_f32()
        : m11(0.0f), m12(0.0f), m13(0.0f), m14(0.0f),
          m21(0.0f), m22(0.0f), m23(0.0f), m24(0.0f),
          m31(0.0f), m32(0.0f), m33(0.0f), m34(0.0f),
          m41(0.0f), m42(0.0f), m43(0.0f), m44(0.0f) {}
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix4_f32( f32 arg )
        : m11(arg), m12(arg), m13(arg), m14(arg),
          m21(arg), m22(arg), m23(arg), m24(arg),
          m31(arg), m32(arg), m33(arg), m34(arg),
          m41(arg), m42(arg), m43(arg), m44(arg) {}
    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix4_f32(
        f32 m11, f32 m12, f32 m13, f32 m14, f32 m21, f32 m22, f32 m23, f32 m24,
        f32 m31, f32 m32, f32 m33, f32 m34, f32 m41, f32 m42, f32 m43, f32 m44 )
        : m11(m11), m12(m12), m13(m13), m14(m14),
          m21(m21), m22(m22), m23(m23), m24(m24),
          m31(m31), m32(m32), m33(m33), m34(m34),
          m41(m41), m42(m42), m43(m43), m44(m44) {}

    TYON_CUDA_SHARED constexpr
    CONSTRUCTOR matrix4_f32( f64 arg )
        : m11(arg), m12(arg), m13(arg), m14(arg),
          m21(arg), m22(arg), m23(arg), m24(arg),
          m31(arg), m32(arg), m33(arg), m34(arg),
          m41(arg), m42(arg), m43(arg), m44(arg) {}


};

struct matrix4_f64
{
    f64 m11; f64 m12; f64 m13; f64 m14;
    f64 m21; f64 m22; f64 m23; f64 m24;
    f64 m31; f64 m32; f64 m33; f64 m34;
    f64 m41; f64 m42; f64 m43; f64 m44;

    TYON_CUDA_SHARED
    constexpr CONSTRUCTOR matrix4_f64();
    TYON_CUDA_SHARED
    constexpr CONSTRUCTOR matrix4_f64( f64 arg );
    TYON_CUDA_SHARED
    constexpr CONSTRUCTOR matrix4_f64( f64 m11, f64 m12, f64 m13, f64 m14, f64 m21, f64 m22, f64 m23, f64 m24, f64 m31, f64 m32, f64 m33, f64 m34, f64 m41, f64 m42, f64 m43, f64 m44);
    TYON_CUDA_SHARED
    explicit constexpr CONSTRUCTOR matrix4_f64( f32 arg );
};

    // // Inline to reduce duplicates across a program
    // template <typename T> constexpr inline T identity_define;
    // template <> constexpr inline matrix4_f32 identity_define<matrix4_f32> = { 1.0, 0.0, 0.0, 0.0,
    //                                                               0.0, 1.0, 0.0, 0.0,
    //                                                               0.0, 0.0, 1.0, 0.0,
    //                                                               0.0, 0.0, 0.0, 1.0 };
    // struct identity_t
    // {
    //     template <typename T>
    //     constexpr operator T() const { return identity_define<T>; }
    // };
    // constexpr inline identity_t identity;

    constexpr
    PROC matrix4_f32_identity() -> matrix4_f32
    {   return { 1.0, 0.0, 0.0, 0.0,
         0.0, 1.0, 0.0, 0.0,
         0.0, 0.0, 1.0, 0.0,
         0.0, 0.0, 0.0, 1.0 };
    }

struct transform_2d
{
  v2_f32 translation;
  v2_f32 rotation;
  v2_f32 scale = { 1.0, 1.0 };
};

struct transform_3d
{
  v3_f32 translation = { 0.0, 0.0, 0.0 };
  v3_f32 rotation = { 0.0, 0.0, 0.0 };
  v3_f32 scale =  { 1.0, 1.0, 1.0 };
};

struct box_2d
{
    v2_f32 position;
    v2_f32 size;
};

struct box_3d
{
    v3_f32 position;
    v3_f32 size;
};

    /** Operators */
// Vector-Matrix
    TYON_CUDA_SHARED
    PROC operator*(const v2_f32 v0, const matrix2_f32 m0) -> v2_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix2_f32 m0, const v2_f32 v0) -> v2_f32;

    TYON_CUDA_SHARED
    PROC operator*(const v3_f32 v0, const matrix3_f32 m0) -> v3_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix3_f32 m0, const v3_f32 v0) -> v3_f32;

    TYON_CUDA_SHARED
    PROC operator*(const v4_f32 v0, const matrix4_f32 m0) -> v4_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix4_f32 m0, const v4_f32 v0) -> v4_f32;



// Matrices
    // Matrix Addition
    TYON_CUDA_SHARED
    PROC operator+(const matrix2_f32 m0, const matrix2_f32 m1) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix2_f64 m0, const matrix2_f64 m1) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator+(const matrix3_f32 m0, const matrix3_f32 m1) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix3_f64 m0, const matrix3_f64 m1) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator+(const matrix4_f32 m0, const matrix4_f32 m1) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix4_f64 m0, const matrix4_f64 m1) -> matrix4_f64;

    // Scalar Addition
    TYON_CUDA_SHARED
    PROC operator+(const matrix2_f32 m0, const f32 s0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator+(const f32 s0, const matrix2_f32 m0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix2_f64 m0, const f64 s0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator+(const f64 s0, const matrix2_f64 m0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator+(const matrix3_f32 m0, const f32 s0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator+(const f32 s0, const matrix3_f32 m0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix3_f64 m0, const f64 s0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator+(const f32 s0, const matrix3_f64 m0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator+(const matrix4_f32 m0, const f32 s0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator+(const f32 s0, const matrix4_f32 m0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator+(const matrix4_f64 m0, const f64 s0) -> matrix4_f64;

    TYON_CUDA_SHARED
    PROC operator+(const f32 s0, const matrix4_f64 m0) -> matrix4_f64;

    // Matrix Subtraction
    TYON_CUDA_SHARED
    PROC operator-(const matrix2_f32 m0, const matrix2_f32 m1) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix2_f64 m0, const matrix2_f64 m1) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator-(const matrix3_f32 m0, const matrix3_f32 m1) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix3_f64 m0, const matrix3_f64 m1) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator-(const matrix4_f32 m0, const matrix4_f32 m1) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix4_f64 m0, const matrix4_f64 m1) -> matrix4_f64;

    // Scalar Subtraction
    TYON_CUDA_SHARED
    PROC operator-(const matrix2_f32 m0, const f32 s0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator-(const f32 s0, const matrix2_f32 m0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix2_f64 m0, const f64 s0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator-(const f64 s0, const matrix2_f64 m0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator-(const matrix3_f32 m0, const f32 s0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator-(const f32 s0, const matrix3_f32 m0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix3_f64 m0, const f64 s0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator-(const f32 s0, const matrix3_f64 m0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator-(const matrix4_f32 m0, const f32 s0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator-(const f32 s0, const matrix4_f32 m0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator-(const matrix4_f64 m0, const f64 s0) -> matrix4_f64;

    TYON_CUDA_SHARED
    PROC operator-(const f32 s0, const matrix4_f64 m0) -> matrix4_f64;

    // Matrix Multiplication
    TYON_CUDA_SHARED
    PROC operator*(const matrix2_f32 m0, const matrix2_f32 m1) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix2_f64 m0, const matrix2_f64 m1) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator*(const matrix3_f32 m0, const matrix3_f32 m1) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix3_f64 m0, const matrix3_f64 m1) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator*(const matrix4_f32 m0, const matrix4_f32 m1) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix4_f64 m0, const matrix4_f64 m1) -> matrix4_f64;

    // Scalar Multiplication
    TYON_CUDA_SHARED
    PROC operator*(const matrix2_f32 m0, const f32 s0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator*(const f32 s0, const matrix2_f32 m0) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix2_f64 m0, const f64 s0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator*(const f64 s0, const matrix2_f64 m0) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC operator*(const matrix3_f32 m0, const f32 s0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator*(const f32 s0, const matrix3_f32 m0) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix3_f64 m0, const f64 s0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator*(const f32 s0, const matrix3_f64 m0) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC operator*(const matrix4_f32 m0, const f32 s0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator*(const f32 s0, const matrix4_f32 m0) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC operator*(const matrix4_f64 m0, const f64 s0) -> matrix4_f64;

    TYON_CUDA_SHARED
    PROC operator*(const f32 s0, const matrix4_f64 m0) -> matrix4_f64;



    /** Functions */

// #######################
// ### Complex Numbers ###
// #######################
template<typename T_real, typename T_imag> struct complex_type
{
    T_real real;
    T_imag imag;
};

// Addition
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator+(complex_type<T_real, T_imag> a, complex_type<T_real, T_imag> b)
{
    return complex_type{ a.real + b.real, a.imag + b.imag };
}

// Subtraction
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator-(complex_type<T_real, T_imag> a, complex_type<T_real, T_imag> b)
{
    return complex_type{ a.real - b.real, a.imag - b.imag };
}

// Multiplication
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator*(complex_type<T_real, T_imag> a, complex_type<T_real, T_imag> b)
{
    return complex_type{ (a.real * b.real) - (a.imag * b.imag), (a.real * b.imag) + (a.imag * b.real) };
}

template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator*(complex_type<T_real, T_imag> a, T_real b)
{
    return complex_type{ a.real * b, a.real * b };
}

// Division
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator/(complex_type<T_real, T_imag> a, complex_type<T_real, T_imag> b)
{
    return complex_type{ ((a.real * b.real) + (a.imag * b.imag)) / ((b.real * b.real) + (b.imag * b.imag)), ((a.imag * b.real) - (a.real * b.imag)) / ((b.real * b.real) + (b.imag * b.imag)) };
}

// Inverse
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC operator-(complex_type<T_real, T_imag> a)
{
    return complex_type{ -a.real, a.imag };
}

// Conjugate
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC complex_conjugate(complex_type<T_real, T_imag> a)
{
    return complex_type{ a.real, -a.imag };
}

// Modulus
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC complex_modulus(complex_type<T_real, T_imag> a)
{
    using std::sqrt;
    return sqrt(a.real * a.real + a.imag * a.imag);
}

// Argument
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC complex_arg(complex_type<T_real, T_imag> a)
{
    return atan2(a.imag, a.real);
}

// Sqrt
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC square_root(complex_type<T_real, T_imag> a)
{
    // Branch cut along negative real axis to follow std::sqrt(std::complex) standard

    T_real x = a.real;
    T_real y = a.imag;

    if(x == static_cast<T_real>(0.0) && y == static_cast<T_real>(0.0))
    {
        return complex_type{ static_cast<T_real>(0.0), static_cast<T_imag>(0.0) };
    }

    T_real mag = hypot(x, y);
    T_real w = std::sqrt((mag + std::abs(x)) / static_cast<T_real>(2.0));

    T_real x2, y2;

    if (x >= static_cast<T_real>(0.0))
    {
        x2 = w;
        y2 = y / (static_cast<T_real>(2.0) * w);
    }
    else
    {
        x2 = std::abs(y) / (static_cast<T_real>(2.0) * w);
        y2 = (y >= static_cast<T_real>(0.0)) ? w : -w;
    }

    return complex_type{ x2, y2 };
}

// Nth Power
template<typename T_real, typename T_imag> TYON_CUDA_SHARED inline PROC power(complex_type<T_real, T_imag> z, T_real n)
{
    T_real x = z.real;
    T_real y = z.imag;

    if (x == static_cast<T_real>(0.0) && y == static_cast<T_real>(0.0))
    {
        if (n == static_cast<T_real>(0.0))
        {
            return complex_type<T_real, T_imag>{ static_cast<T_real>(1.0), static_cast<T_imag>(0.0) };
        }
        else if (n > static_cast<T_real>(0.0))
        {
            return complex_type<T_real, T_imag>{ static_cast<T_real>(0.0), static_cast<T_imag>(0.0) };
        }
    }

    T_real abs_r = tyon::complex_modulus(z);
    T_real arg = tyon::complex_arg(z);

    T_real r_n = pow(abs_r, n);
    T_real theta_n = n * arg;

    T_real cos_theta, sin_theta;

    #ifdef __CUDA_ARCH__
        sincos(theta_n, &sin_theta, &cos_theta);
    #else
        cos_theta = cos(theta_n);
        sin_theta = sin(theta_n);
    #endif

    return complex_type<T_real, T_imag>{ r_n * cos_theta, static_cast<T_imag>(r_n * sin_theta)};
}



// ####################
// ### Dual Numbers ###
// ####################
template<typename T_real, typename T_dual> struct dual_type
{
    T_real real;
    T_dual dual;
};

// Addition
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator+(dual_type<T_real, T_dual> a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a.real + b.real, a.dual + b.dual };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator+(dual_type<T_real, T_dual> a, T_real b)
{
    return dual_type{ a.real + b, a.dual };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator+(T_real a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a + b.real, b.dual };
}

// Subtraction
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator-(dual_type<T_real, T_dual> a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a.real - b.real, a.dual - b.dual };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator-(dual_type<T_real, T_dual> a, T_real b)
{
    return dual_type{ a.real - b, a.dual };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator-(T_real a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a - b.real, -b.dual };
}

// Multiplication
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator*(dual_type<T_real, T_dual> a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a.real * b.real, b.real * a.dual + a.real * b.dual };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator*(dual_type<T_real, T_dual> a, T_real b)
{
    return dual_type{ a.real * b, a.dual * b };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator*(T_real a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a * b.real, a * b.dual };
}

// Division
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator/(dual_type<T_real, T_dual> a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a.real / b.real, (a.dual / b.real) - (a.real * b.dual) / (b.real * b.real) };
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator/(dual_type<T_real, T_dual> a, T_real b)
{
    return dual_type{ a.real / b, a.dual / b};
}

template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator/(T_real a, dual_type<T_real, T_dual> b)
{
    return dual_type{ a / b.real, -(a / (b.real * b.real)) * b.dual };
}

// Inversion
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC operator-(dual_type<T_real, T_dual> a)
{
    return dual_type{ -a.real, -a.dual };
}

// Compound assigments

// Square root
template<typename T_real, typename T_dual> TYON_CUDA_SHARED inline PROC square_root(dual_type<T_real, T_dual> a)
{
    using std::sqrt;
    return dual_type{ sqrt(a.real), a.dual / (static_cast<T_real>(2.0) * sqrt(a.real)) };
}

// ---- trigonometry (moved from tachyon_math.h/.cpp) ----
// Thin wrappers over std::sin/cos/... (<cmath> only). Definitions are
// inline in-header, same as square_root/power above; no TU needed.

TYON_CUDA_SHARED inline
PROC sinus(const f32 a) -> f32
{   return std::sinf(a); }

TYON_CUDA_SHARED inline
PROC sinus(const f64 a) -> f64
{   return std::sin(a); }

TYON_CUDA_SHARED inline
PROC cosinus(const f32 a) -> f32
{   return std::cosf(a); }

TYON_CUDA_SHARED inline
PROC cosinus(const f64 a) -> f64
{   return std::cos(a); }

TYON_CUDA_SHARED inline
PROC tangent(const f32 a) -> f32
{   return std::tanf(a); }

TYON_CUDA_SHARED inline
PROC tangent(const f64 a) -> f64
{   return std::tan(a); }

TYON_CUDA_SHARED inline
PROC arcsin(const f32 a) -> f32
{   return std::asinf(a); }

TYON_CUDA_SHARED inline
PROC arcsin(const f64 a) -> f64
{   return std::asin(a); }

TYON_CUDA_SHARED inline
PROC arccos(const f32 a) -> f32
{   return std::acosf(a); }

TYON_CUDA_SHARED inline
PROC arccos(const f64 a) -> f64
{   return std::acos(a); }

TYON_CUDA_SHARED inline
PROC arctan(const f32 a) -> f32
{   return atanf(a); }

TYON_CUDA_SHARED inline
PROC arctan(const f64 a) -> f64
{   return atan(a); }

TYON_CUDA_SHARED inline
PROC arctan2(const f32 x, const f32 y) -> f32
{   return std::atan2f(x,y); }

TYON_CUDA_SHARED inline
PROC arctan2(const f64 x, const f64 y) -> f64
{   return std::atan2(x,y); }



// Matrix
    // Rotation
    TYON_CUDA_SHARED
    PROC general_2d_rotation_matrix(const f32 theta) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC general_2d_rotation_matrix(const f64 theta) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC general_3d_rotation_matrix(const f32 r_x, const f32 r_y, const f32 r_z) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC general_3d_rotation_matrix(const f64 r_x, const f64 r_y, const f64 r_z) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC euler_rotation_matrix(const f32 theta, const v3_f32 u) -> matrix3_f32;



    // Transpose
    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix2_f32 m) -> matrix2_f32;

    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix2_f64 m) -> matrix2_f64;

    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix3_f32 m) -> matrix3_f32;

    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix3_f64 m) -> matrix3_f64;

    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix4_f32 m) -> matrix4_f32;

    TYON_CUDA_SHARED
    PROC transpose_matrix(const matrix4_f64 m) -> matrix4_f64;


// ---- numeric limit constants (moved from tachyon_math.h) ----

constexpr inline f32 f32_infinity = std::numeric_limits<f32>::infinity();
constexpr inline f32 f32_epsilon = std::numeric_limits<f32>::epsilon();
constexpr inline f32 f32_high = std::numeric_limits<f32>::max();
constexpr inline f32 f32_small = std::numeric_limits<f32>::min();
constexpr inline f32 f32_low = std::numeric_limits<f32>::lowest();
constexpr inline f32 f32_nan = std::numeric_limits<f32>::quiet_NaN();
constexpr inline f32 f32_nan_signal = std::numeric_limits<f32>::signaling_NaN();
constexpr inline f32 f32_subnormal_min = std::numeric_limits<f32>::denorm_min();
constexpr inline f32 f32_max_round_error = std::numeric_limits<f32>::round_error();

constexpr inline f64 f64_infinity = std::numeric_limits<f64>::infinity();
constexpr inline f64 f64_epsilon = std::numeric_limits<f64>::epsilon();
constexpr inline f64 f64_high = std::numeric_limits<f64>::max();
constexpr inline f64 f64_small = std::numeric_limits<f64>::min();
constexpr inline f64 f64_low = std::numeric_limits<f64>::lowest();
constexpr inline f64 f64_nan = std::numeric_limits<f64>::quiet_NaN();
constexpr inline f64 f64_nan_signal = std::numeric_limits<f64>::signaling_NaN();
constexpr inline f64 f64_subnormal_min = std::numeric_limits<f64>::denorm_min();
constexpr inline f64 f64_max_round_error = std::numeric_limits<f64>::round_error();

struct v2_i64
{
    i64 x;
    i64 y;

    constexpr CONSTRUCTOR v2_i64() : x(0), y(0) { }
    constexpr CONSTRUCTOR v2_i64( i64 arg ) : x(arg), y(arg) {}
    constexpr CONSTRUCTOR v2_i64( i64 _x, i64 _y ) : x(_x), y(_y) {}
};

TYON_CUDA_SHARED constexpr
PROC array_2d_index( v2_i64 position, v2_i64 size ) -> i64
{
    i64 index = position.x + (position.y * size.x);
    i64 index_max = (size.x * size.y);
    bool out_of_bounds = (index >= index_max);
    if (out_of_bounds) { return -1; }
    return index;
}

TYON_CUDA_SHARED constexpr
PROC array_2d_index( v2_i64 position, v2_i64 size, i64 stride ) -> i64
{
    i64 index = position.x + (position.y * stride);
    i64 index_max = (size.x * size.y);
    bool out_of_bounds = (index >= index_max);
    return (out_of_bounds ? -1 : index);
}

TYON_CUDA_SHARED constexpr
PROC array_2d_inverse_index( i64 position, v2_i64 size ) -> v2_i64
{
    v2_i64 result {};
    i64 size_x_remainder = (position % size.x);
    result.x = size_x_remainder;
    result.y = (position - size_x_remainder) / size.y;
    return result;
}

TYON_CUDA_SHARED constexpr
PROC array_2d_inverse_index( i64 position, v2_i64 size, i64 stride ) -> v2_i64
{
    v2_i64 result {};
    i64 size_x_remainder = (position % size.x);
    result.x = size_x_remainder;
    result.y = (position - size_x_remainder) / size.y;
    return result;
}

/* transfer_quantity / transfer_quantity_all use
 * TYON_PRIMITIVE_POSIT_GOOD (tachyon_code_helpers.h) as the
 * ERROR_GUARD substitute for pre-init code. */

template <typename T>
TYON_CUDA_SHARED constexpr
PROC transfer_quantity( T* sender, T* receiver, T quantity ) -> bool
{
    TYON_PRIMITIVE_POSIT_GOOD( *sender >= 0, "Negative sender quantities are impossible" );
    bool quantity_exceeds_sender = (quantity > *sender);
    if (quantity_exceeds_sender) { return false; }
    *sender -= quantity;
    *receiver += quantity;
    return true;
}

template <typename T>
TYON_CUDA_SHARED constexpr
PROC transfer_quantity_all( T* sender, T* receiver ) -> bool
{
    TYON_PRIMITIVE_POSIT_GOOD( *sender >= 0, "Negative sender quantities are impossible" );
    T quantity = *sender;
    *sender = 0;
    *receiver += quantity;
    return true;
}

} // namespace tyon
