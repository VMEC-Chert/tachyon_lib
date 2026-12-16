#pragma once

/* Primitive containers: Minimal dependency pre-init code needed for thin
 * scenarios and to bootstrap subsystems like library_context
 *
 */

#if (TYON_MINI_LIBRARY)
    #include "tachyon_compiler_reflection.h"
    #include "tachyon_code_helpers.h"
    #include "tachyon_primitive_math.h"
    #include <cstring>
    // for placement new
    #include <new>
#endif // TYON_MINI_LIBRARY

namespace tyon
{

/* The primitive allocator interface: the same allocate/deallocate
 * pair the fat `i_allocator` exposes (`tachyon_library.h:472,475`),
 * declared primitive-side so pre-init code needs no fat header.
 * Fat allocators adapt to it where `i_allocator` is complete. */
struct primitive_allocator_iface
{
    virtual PROC allocate_raw( isize bytes, isize alignment = 1 ) -> void* PURE;
    virtual PROC deallocate( void* pointer ) -> void PURE;
    virtual DESTRUCTOR ~primitive_allocator_iface() {}
};

/* Bump allocator over a fixed pool.
 *
 * Note:  pool is blank at construction and re-blanked
 * wholesale by `reset()`
 *
 * NOTE: Non movable
 */
template <isize pool_capacity>
struct primitive_allocator : primitive_allocator_iface
{
    alignas(16) byte memory[pool_capacity]{};
    isize size_reserved = 0;
    isize size_ = 0;

    CONSTRUCTOR primitive_allocator()
    {
        static_assert( pool_capacity >= 0, "pool capacity is negative" );
        size_reserved = pool_capacity;
        size_ = 0;
    }

    COPY_CONSTRUCTOR primitive_allocator( const primitive_allocator& arg ) = delete;
    MOVE_CONSTRUCTOR primitive_allocator( primitive_allocator&& arg ) = delete;
    PROC operator= ( const primitive_allocator& rhs ) = delete;
    PROC operator= ( primitive_allocator&& rhs ) = delete;

    /** The pool is embedded (`memory`), so the only broken states
     * are impossible construction and exhaustion — the latter is
     * the only soft path; contracts trap. No per-allocation
     * zeroing: the pool is blank at construction and re-blanked
     * wholesale by reset(), and the bump only moves forward
     * between resets, so handed-out ranges are already blank.
     * Placement construction overwrites active elements on top. */
    PROC allocate( isize bytes, isize alignment, isize* i_offset ) -> void*
    {
        TYON_PRIMITIVE_POSIT_BAD( size_reserved < 0, "pool capacity is negative" );
        TYON_PRIMITIVE_POSIT_BAD( size_ < 0, "pool used is negative" );
        TYON_PRIMITIVE_POSIT_BAD( size_ > size_reserved, "pool used exceeds capacity" );
        TYON_PRIMITIVE_POSIT_BAD( bytes < 0, "byte request is negative" );
        TYON_PRIMITIVE_POSIT_BAD( alignment <= 0, "alignment must be positive" );
        TYON_PRIMITIVE_POSIT_GOOD( i_offset != nullptr, "offset out-param is null" );
        if (i_offset != nullptr) { *i_offset = -1; }
        bool invalid_pool = (size_reserved < 0);
        bool bad_request = (bytes < 0 || alignment <= 0 || i_offset == nullptr);
        if (invalid_pool || bad_request) { return nullptr; }
        isize advance = size_;
        isize remainder = advance % alignment;
        bool pad_needed = (remainder != 0);
        if (pad_needed) { advance = advance + (alignment - remainder); }
        isize remaining = size_reserved - advance;
        bool fits = (remaining >= bytes);
        if (fits == false) { return nullptr; }
        void* pointer = static_cast<void*>( memory + advance );
        size_ = advance + bytes;
        *i_offset = advance;
        return pointer;
    }

    PROC allocate_raw( isize bytes, isize alignment = 1 ) -> void* override
    {
        isize i_offset = -1;
        return allocate( bytes, alignment, &i_offset );
    }

    void deallocate( void* pointer ) override
    {   (void)pointer; }

    /* Zeroes the whole pool and rewinds.
       NOTE: All pointers will be invalid after this. */
    PROC reset() -> void
    {
        std::memset( memory, 0, static_cast<usize>( size_reserved ) );
        size_ = 0;
    }
};

/* Owning array mirroring `tyon::array`.
 * NOTE: `push_tail` requires reserved space from change_allocation and returns false when full.
 */
template <typename T>
struct primitive_array
{
    T* data = nullptr;
    isize size_reserved = 0;
    isize size_ = 0;
    /* Allocator that produced `data`, as in `pointer<T>::allocator_`
    primitive_allocator_iface* allocator_ = nullptr;
    /* Enforce RAII, as in `tyon::array` (`tachyon_containers.h:299`). */
    bool autofree = true;

    CONSTRUCTOR primitive_array()
    {
    }

    /* Copying is deleted: a copied descriptor would alias the same
     * pool block under two owners, and the next grow or destructor
     * would then act on storage both owners believe is theirs.
     * Elements that need duplicating are copied element-wise. */
    COPY_CONSTRUCTOR primitive_array( const primitive_array& arg ) = delete;
    PROC operator= ( const primitive_array& rhs ) = delete;

    /* Move transfers the whole descriptor and leaves the source
     * empty (moved-from, `autofree = false`): its destructor
     * releases nothing, and a later `push_tail` on it fails rather
     * than resurrecting the transferred block. Mirrors
     * `tyon::array` move (`tachyon_containers.h:334-349`). */
    MOVE_CONSTRUCTOR primitive_array( primitive_array&& arg )
        : data( arg.data ), size_reserved( arg.size_reserved ),
          size_( arg.size_ ), allocator_( arg.allocator_ ),
          autofree( arg.autofree )
    {
        arg.data = nullptr;
        arg.size_reserved = 0;
        arg.size_ = 0;
        arg.allocator_ = nullptr;
        arg.autofree = false;
    }

    /* Destructor cleans up (see `cleanup`). Mirrors `~array`. */
    DESTRUCTOR ~primitive_array()
    {
        cleanup();
    }

    /* Free swap via ADL: O(1) exchange of the backing buffer and
     * its bookkeeping. Neither side allocates or destroys. */
    friend
    PROC swap( primitive_array& lhs, primitive_array& rhs ) -> void
    {
        T* tmp_data = lhs.data;
        isize tmp_size_reserved = lhs.size_reserved;
        isize tmp_size_ = lhs.size_;
        bool tmp_autofree = lhs.autofree;
        lhs.data = rhs.data;
        lhs.size_reserved = rhs.size_reserved;
        lhs.size_ = rhs.size_;
        lhs.autofree = rhs.autofree;
        rhs.data = tmp_data;
        rhs.size_reserved = tmp_size_reserved;
        rhs.size_ = tmp_size_;
        rhs.autofree = tmp_autofree;
        primitive_allocator_iface* tmp_allocator = lhs.allocator_;
        lhs.allocator_ = rhs.allocator_;
        rhs.allocator_ = tmp_allocator;
    }

    /* Move assignment via `swap`, the original objet ends up owning the old
     * block and releases it as it goes out of scope. */
    PROC operator= ( primitive_array&& rhs ) -> primitive_array&
    {
        swap( *this, rhs );
        return *this;
    }

    /* Destroys the active range, zeroes the reserved range, and
     * resets to empty. Mirrors `array::cleanup`*/
    PROC cleanup() -> void
    {
        bool owns_buffer = this->autofree;
        if (owns_buffer)
        {
            for (isize i_element = 0; i_element < size_; ++i_element)
            {
                data[i_element].~T();
            }
            bool has_block = (data != nullptr);
            if (has_block)
            {
                isize byte_amount = size_reserved * static_cast<isize>( sizeof( T ) );
                /* Elements are already destroyed; scrubbing the raw
                 * storage bytes is the free-side zero invariant. */
                std::memset( static_cast<void*>( data ), 0,
                    static_cast<usize>( byte_amount ) );
            }
            bool has_allocator = (allocator_ != nullptr);
            if (has_block && has_allocator)
            {   allocator_->deallocate( static_cast<void*>( data ) ); }
        }
        data = nullptr;
        size_reserved = 0;
        size_ = 0;
    }

    /* Destroys the active range (0 to size_) only. Reserved capacity and the
     * recorded allocator are kept. */
    PROC destroy_active_range() -> void
    {
        if (data == nullptr) { size_ = 0; return; }
        for (isize i_element = 0; i_element < size_; ++i_element)
        {
            data[i_element].~T();
        }
        size_ = 0;
    }

    /* The resize implementation behind the two public overloads.
     * Allocates the fresh block through `new_allocator`, moves the
     * surviving prefix, then destroys/deallocates the old block
     * through `old_allocator` (the producer of the current block).
     * The two differ only when re-homing; fat `array` captures
     * `old_allocator` before `allocator_set` for the same reason
     * (`tachyon_containers.h:412,422,447`). `0` releases through
     * `old_allocator` via `cleanup`. Failed allocation returns
     * false and leaves the array untouched. */
    PROC change_allocation_impl( primitive_allocator_iface* new_allocator,
        primitive_allocator_iface* old_allocator, isize count ) -> bool
    {
        TYON_PRIMITIVE_POSIT_GOOD( count >= 0, "allocation count is negative" );
        if (count == 0)
        {
            /* Cleanup first, while `allocator_` still records the
             * producer of the current block; only then re-record.
             * (Overwriting first freed the old block through the
             * wrong allocator on re-home-to-zero.) */
            cleanup();
            allocator_ = new_allocator;
            return true;
        }
        bool same_reservation = (count == size_reserved);
        if (same_reservation)
        {
            allocator_ = new_allocator;
            return true;
        }
        /* Overflow check runs before the multiply: after the multiply
         * the comparison would already be UB. */
        constexpr isize isize_max = 0x7fffffffffffffff;
        isize item_size = static_cast<isize>( sizeof( T ) );
        bool size_overflows = (item_size > 0)
            && (count > (isize_max / item_size));
        if (size_overflows) { return false; }
        TYON_PRIMITIVE_POSIT_GOOD( new_allocator != nullptr,
            "change_allocation with no recorded allocator" );
        void* pointer = new_allocator->allocate_raw( count * item_size,
            static_cast<isize>( alignof( T ) ) );
        bool storage_ok = (pointer != nullptr);
        if (storage_ok == false) { return false; }
        T* fresh_data = static_cast<T*>( pointer );
        T* old_data = data;
        isize survive_size = size_;
        bool would_truncate = (survive_size > count);
        if (would_truncate) { survive_size = count; }
        for (isize i_element = 0; i_element < survive_size; ++i_element)
        {
            new( &fresh_data[i_element] ) T( static_cast<T&&>( data[i_element] ) );
        }
        /* Destroy the old range, scrub it, and deallocate the old
         * block through its producing allocator, gated by
         * `autofree` like `cleanup`. */
        if (autofree)
        {
            for (isize i_element = 0; i_element < size_; ++i_element)
            {
                data[i_element].~T();
            }
            bool has_old_block = (old_data != nullptr);
            if (has_old_block)
            {
                isize old_bytes = size_reserved * item_size;
                /* Old elements are already destroyed; scrub raw bytes. */
                std::memset( static_cast<void*>( old_data ), 0,
                    static_cast<usize>( old_bytes ) );
            }
            bool has_old_allocator = (old_allocator != nullptr);
            if (has_old_block && has_old_allocator)
            {   old_allocator->deallocate( static_cast<void*>( old_data ) ); }
        }
        data = fresh_data;
        size_reserved = count;
        size_ = survive_size;
        allocator_ = new_allocator;
        return true;
    }

    /* Records `allocator` and forwards, as
     * `array::change_allocation` (`tachyon_containers.h:398-402`),
     * except the producing allocator is saved first so the old
     * block is released through it on re-homing. */
    PROC change_allocation( primitive_allocator_iface* allocator, isize count ) -> bool
    {
        primitive_allocator_iface* old_allocator = allocator_;
        return change_allocation_impl( allocator, old_allocator, count );
    }

    /* Resizes the allocation to `count` elements through the
     * recorded allocator (up or down; `0` releases everything).
     * No `g_allocator` fallback pre-init: a null recorded
     * allocator traps (contract violation). Fat twin:
     * `tyon::array::change_allocation(count)`
     * (`tachyon_containers.h:409-453`), minus the default-construct
     * of the inactive range (primitive pushes construct on append). */
    PROC change_allocation( isize count ) -> bool
    {
        return change_allocation_impl( allocator_, allocator_, count );
    }

    /* Append. No allocation: caller should use `change_allocation`) first.
       NOTE: Returns false when full. */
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

    PROC push_tail( T&& item ) -> bool
    {
        isize size_after_push = size_ + 1;
        bool room = (size_after_push <= size_reserved);
        if (room == false) { return false; }
        bool storage_ok = (data != nullptr);
        if (storage_ok == false) { return false; }
        new( &data[size_] ) T( static_cast<T&&>( item ) );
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
    {   return this->size_; }

    PROC empty() const -> bool
    {   return (this->size_ == 0);  }

    PROC operator[]( isize i_index ) const -> char
    {   TYON_PRIMITIVE_POSIT_GOOD( in_range_i64( i_index, 0, size_ - 1 ),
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
    {   return !(*this == rhs); }
};

} // namespace tyon
