#pragma once

/* Primitive containers: pre-init code (before library_context_init).
 * Minimal deps: tachyon_code_helpers.h (isize/byte/PROC macros,
 * TYON_PRIMITIVE_POSIT_*) + tachyon_primitive_math.h (in_range_i64).
 * No STL, no g_allocator, no logging.
 * Header-only: no TU, like tachyon_primitive_math.h. Callers supply
 * memory; "grow" means a fresh bump allocation (old bump storage is
 * left in the pool - reset() reclaims it).
 */

// NOTE: If we're using this library in a tiny low dependency configuration, include headers manually
#if (TYON_MINI_LIBRARY)
    #include "tachyon_compiler_reflection.h"
    #include "tachyon_code_helpers.h"
    #include "tachyon_primitive_math.h"
    // for placement new
    #include <new>
#endif // TYON_MINI_LIBRARY

namespace tyon
{

/* Bump allocator over a fixed pool. Callers reset() between runs
 * instead of allocating a fresh pool. Alignment pads the bump;
 * allocate() returns nullptr on exhaustion (not an exception). */
template <isize pool_capacity>
struct primitive_allocator
{
    alignas(16) byte memory[pool_capacity]{};
    isize size_reserved = 0;
    isize used = 0;

    CONSTRUCTOR primitive_allocator()
    {
        static_assert( pool_capacity >= 0, "pool capacity is negative" );
        size_reserved = pool_capacity;
        used = 0;
    }

    PROC allocate( isize bytes, isize alignment, isize* i_offset ) -> void*
    {
        /* The pool is embedded (`memory`), so the only broken states
         * are impossible construction and exhaustion — the latter is
         * the only soft path; contracts trap. */
        TYON_PRIMITIVE_POSIT_BAD( size_reserved < 0, "pool capacity is negative" );
        TYON_PRIMITIVE_POSIT_BAD( used < 0, "pool used is negative" );
        TYON_PRIMITIVE_POSIT_BAD( used > size_reserved, "pool used exceeds capacity" );
        TYON_PRIMITIVE_POSIT_BAD( bytes < 0, "byte request is negative" );
        TYON_PRIMITIVE_POSIT_BAD( alignment <= 0, "alignment must be positive" );
        TYON_PRIMITIVE_POSIT_GOOD( i_offset != nullptr, "offset out-param is null" );
        if (i_offset != nullptr) { *i_offset = -1; }
        bool invalid_pool = (size_reserved < 0);
        bool bad_request = (bytes < 0 || alignment <= 0 || i_offset == nullptr);
        if (invalid_pool || bad_request) { return nullptr; }
        isize advance = used;
        isize remainder = advance % alignment;
        bool pad_needed = (remainder != 0);
        if (pad_needed) { advance = advance + (alignment - remainder); }
        isize remaining = size_reserved - advance;
        bool fits = (remaining >= bytes);
        if (fits == false) { return nullptr; }
        void* pointer = static_cast<void*>( memory + advance );
        used = advance + bytes;
        *i_offset = advance;
        return pointer;
    }

    PROC reset() -> void
    {
        used = 0;
    }
};

/* Fixed-size array over bump memory. Allocation happens on resize
 * (`change_allocation`), not on push: `push_tail` requires room
 * already reserved and returns false when full. */
template <typename T>
struct primitive_array
{
    T* data = nullptr;
    isize size_reserved = 0;
    isize size_ = 0;

    /* The count field is spelled `size_` (trailing underscore
     * avoids the `size()` method); `size()` is the accessor, kept
     * unchanged so callers read `.size()`. */


    CONSTRUCTOR primitive_array()
    {
    }

    COPY_CONSTRUCTOR primitive_array( const primitive_array& arg )
        : data( arg.data ), size_reserved( arg.size_reserved ), size_( arg.size_ )
    {
    }

    MOVE_CONSTRUCTOR primitive_array( primitive_array&& arg )
        : data( arg.data ), size_reserved( arg.size_reserved ), size_( arg.size_ )
    {
        arg.data = nullptr;
        arg.size_reserved = 0;
        arg.size_ = 0;
    }

    friend
    PROC swap( primitive_array& lhs, primitive_array& rhs ) -> void
    {
        T* tmp_data = lhs.data;
        isize tmp_size_reserved = lhs.size_reserved;
        isize tmp_size_ = lhs.size_;
        lhs.data = rhs.data;
        lhs.size_reserved = rhs.size_reserved;
        lhs.size_ = rhs.size_;
        rhs.data = tmp_data;
        rhs.size_reserved = tmp_size_reserved;
        rhs.size_ = tmp_size_;
    }

    PROC operator= ( primitive_array&& rhs ) -> primitive_array&
    {
        data = rhs.data;
        size_reserved = rhs.size_reserved;
        size_ = rhs.size_;
        rhs.data = nullptr;
        rhs.size_reserved = 0;
        rhs.size_ = 0;
        return *this;
    }

    /* Deep copy copies storage descriptor (shallow, pool-owned).
     * Callers who need independent storage copy element-wise. */
    PROC operator= ( const primitive_array& rhs ) -> primitive_array&
    {
        data = rhs.data;
        size_reserved = rhs.size_reserved;
        size_ = rhs.size_;
        return *this;
    }

    /* Resize: allocate fresh storage for `count`, then
     * copy-construct the live range into it. `count` may be smaller
     * than the live count: only `count` elements survive, `size_`
     * shrinks with them. This is the only place allocation occurs. */
    template <isize pool_capacity>
    PROC change_allocation( primitive_allocator<pool_capacity>& allocator,
        isize count ) -> bool
    {
        TYON_PRIMITIVE_POSIT_GOOD( count >= 0, "allocation count is negative" );
        bool no_room_needed = (count <= size_reserved);
        if (no_room_needed)
        {
            /* Already enough room: shrinking storage here would be a
             * bump leak for nothing (allocators do not free), and the
             * array may hand-share storage with another array, so
             * keep what it has. Only grow ever reallocates. */
            return true;
        }
        /* Overflow check runs before the multiply: after the multiply
         * the comparison would already be UB. */
        constexpr isize isize_max = 0x7fffffffffffffff;
        isize item_size = static_cast<isize>( sizeof( T ) );
        bool size_overflows = (item_size > 0)
            && (count > (isize_max / item_size));
        if (size_overflows) { return false; }
        isize byte_amount = count * item_size;
        isize item_align = static_cast<isize>( alignof( T ) );
        isize i_offset = -1;
        void* pointer = allocator.allocate( byte_amount, item_align, &i_offset );
        bool storage_ok = (pointer != nullptr);
        if (storage_ok == false) { return false; }
        T* fresh_data = static_cast<T*>( pointer );
        isize copy_size = size_;
        if (copy_size > count) { copy_size = count; }
        bool copy_negative = (copy_size < 0);
        if (copy_negative) { copy_size = 0; }
        bool empty_copy = (copy_size == 0);
        if (empty_copy == false)
        {
            for (isize i_element = 0; i_element < copy_size; ++i_element)
            {
                new( &fresh_data[i_element] ) T( data[i_element] );
            }
        }
        data = fresh_data;
        size_reserved = count;
        /* Live elements are copy-constructed into the fresh block;
         * if `count` was below the old count, `size_` shrinks too. */
        bool shrank = (count < size_);
        if (shrank) { size_ = count; }
        return true;
    }

    /* Append. No allocation: caller guarantees room (usually via
     * `change_allocation` first). Returns false when full. */
    PROC push_tail( const T& item ) -> bool
    {
        isize size_after_push = size_ + 1;
        bool room = (size_after_push <= size_reserved);
        if (room == false) { return false; }
        bool storage_ok = (data != nullptr);
        if (storage_ok == false) { return false; }
        new( &data[size_] ) T( item );
        size_ = size_after_push;
        return true;
    }

    /* Bounds-checked by explicit_t-free indexing: callers must pass
     * 0 <= i_index < size. POSIT traps otherwise. */
    PROC operator[]( isize i_index ) -> T&
    {
        TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
            "index outside primitive_array" );
        return data[i_index];
    }

    PROC operator[]( isize i_index ) const -> const T&
    {
        TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
            "index outside primitive_array" );
        return data[i_index];
    }

    PROC size() const -> isize
    {
        return this->size_;
    }

    PROC empty() const -> bool
    {
        return (this->size_ == 0);
    }
};

/* Fat span over borrowed memory (no ownership). Bounds-checked. */
template <typename T>
struct primitive_span
{
    T* data = nullptr;
    isize size_ = 0;

    PROC operator[]( isize i_index ) -> T&
    {
        TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
            "index outside primitive_span" );
        return data[i_index];
    }

    PROC operator[]( isize i_index ) const -> const T&
    {
        TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
            "index outside primitive_span" );
        return data[i_index];
    }

    PROC size() const -> isize
    {
        return this->size_;
    }

    PROC empty() const -> bool
    {
        return (this->size_ == 0);
    }
};

/* Constexpr primitive string: a borrowed literal plus its length.
 * The length rides with the pointer, so comparison is `size` +
 * `operator==`, no null scans, no cstring. Constructible from a
 * string literal in constexpr contexts; comparable with char arrays
 * the same way. Zero deps (code_helpers only).
 */
struct primitive_string
{
    cstring data = nullptr;
    isize size_ = 0;

    CONSTRUCTOR primitive_string() = default;
    constexpr
    CONSTRUCTOR primitive_string( cstring arg ) : data( arg ), size_( 0 )
    {
        /* Count on construction so the literal keeps its length.
         * Same loop as `subsystem_name_match` used to do. */
        i64 i_total = 0;
        while (arg[i_total] != '\0') { i_total = i_total + 1; }
        size_ = i_total;
    }

    PROC size() const -> isize
    {
        return this->size_;
    }

    PROC empty() const -> bool
    {
        return (this->size_ == 0);
    }

    PROC operator[]( isize i_index ) const -> char
    {
        TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
            "index outside primitive_string" );
        return data[i_index];
    }

    /* Exact compare: equal lengths, equal bytes. */
    PROC operator==( const primitive_string& rhs ) const -> bool
    {
        bool length_differs = (size_ != rhs.size_);
        if (length_differs) { return false; }
        for (isize i_char = 0; i_char < size_; ++i_char)
        {
            bool char_differs = (data[i_char] != rhs.data[i_char]);
            if (char_differs) { return false; }
        }
        return true;
    }

    PROC operator!=( const primitive_string& rhs ) const -> bool
    {
        return !(*this == rhs);
    }
};

} // namespace tyon
