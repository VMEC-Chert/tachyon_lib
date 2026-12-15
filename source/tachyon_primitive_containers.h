#pragma once

/* DRAFT scaffolding: primitive containers. One dependency -
 * tachyon_code_helpers.h (fixed-width aliases). No STL, no allocators,
 * no logging. Types only; callers supply memory via a
 * primitive_allocator or raw buffers. Intent: code that must run before
 * library_context_init (g_allocator / g_logger unavailable).
 *
 * Must stay includable from any TU in any order (after code_helpers).
 */

#include "tachyon_code_helpers.h"

namespace tyon
{

/* Bump allocator over a caller-provided pool. allocate() returns
 * nullptr on exhaustion (not an exception). */
struct primitive_allocator
{
    byte* base = nullptr;
    isize capacity = 0;
    isize used = 0;

    PROC allocate( isize bytes, isize alignment, isize* i_offset ) -> void*;
    PROC reset() -> void;
};

/* Static pool allocator: fixed buffer, no heap. Subclassable into an
 * i_allocator bridge later (post-init handoff). */
template <isize pool_capacity>
struct static_allocator : primitive_allocator
{
    alignas(16) byte memory[pool_capacity]{};
    static_allocator();
};

/* Fixed-capacity array. push_tail returns false on full. */
template <typename T>
struct primitive_array
{
    T* data = nullptr;
    isize capacity = 0;
    isize count = 0;

    PROC push_tail( primitive_allocator& allocator, const T& item ) -> bool;
    PROC push_tail_unbounded( const T& item ) -> bool;
    PROC operator[]( isize i_index ) -> T&;
    PROC operator[]( isize i_index ) const -> const T&;
    PROC size() const -> isize;
    PROC empty() const -> bool;
};

/* Fat span over borrowed memory (no ownership). */
template <typename T>
struct primitive_span
{
    T* data = nullptr;
    isize count = 0;
};

} // namespace tyon
