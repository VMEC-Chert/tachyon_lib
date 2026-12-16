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

struct u128;

struct raw_pointer
{
    byte* data = nullptr;

    COPY_CONSTRUCTOR raw_pointer()
    {}

    COPY_CONSTRUCTOR raw_pointer( const raw_pointer& rhs )
    { this->data = rhs.data; }

    CONSTRUCTOR raw_pointer( void* rhs )
    { this->data = reinterpret_cast<byte*>(rhs); }

    COPY_ASSIGNMENT PROC operator=( const raw_pointer& rhs ) -> raw_pointer&
    { this->data = rhs.data;
        return *this;
    }

    inline byte&
    operator [] ( i64 arg)
    { return data[arg]; }

    template <typename T>
    T*
    stride( i64 arg )
    {
        T* base = reinterpret_cast<T*>( data );
        return  (base + arg);
    }

    template <typename T>
    T&
    stride_as( i64 arg )
    { return reinterpret_cast<T*>(data)[arg]; }

    template <typename T>
    TYON_FORCEINLINE T&
    as()
    { return *reinterpret_cast<T*>(data); }

    TYON_FORCEINLINE u32&
    as_u32()
    { return *reinterpret_cast<u32*>(data); }

    TYON_FORCEINLINE u64&
    as_u64()
    { return *reinterpret_cast<u64*>(data); }

    TYON_FORCEINLINE u128&
    as_u128()
    { return *reinterpret_cast<u128*>(data); }

    TYON_FORCEINLINE byte&
    operator * ()
    { return (*data); }

    raw_pointer
    operator + ( i64 rhs )
    { return raw_pointer { data + rhs }; }

    void
    operator += ( i64 rhs )
    { this->data += rhs; }

    raw_pointer
    operator - ( i64 rhs )
    { return raw_pointer { data - rhs }; }

    void
    operator -= ( i64 rhs )
    { this->data -= rhs; }

    raw_pointer
    operator ++ ()
    { this->data += 1; return *this; }

    raw_pointer
    operator ++ ( i32 )
    {
        raw_pointer result = *this;
        this->data += 1;
        return result;
    }

    inline
    operator void* ()
    { return data; }

    template <typename T>
    inline
    operator T* ()
    { return reinterpret_cast<T*>( data ); }

    inline bool
    operator == ( std::nullptr_t rhs )
    { (void)(rhs); return data == nullptr; }

    inline bool
    operator != ( std::nullptr_t rhs )
    { (void)(rhs); return data != nullptr; }
};

struct allocator_info
{
    isize os_reserved {};
    isize os_physical {};
    isize user_allocated {};
    i64 churn {};
    isize churn_bytes {};
    i64 allocations {};
    i64 deallocations {};
    i64 blanked_blocks {};
    i64 blocks {};
    isize block_size {};
    isize os_page_size {};
    isize os_large_page_size {};
};

struct i_allocator
{
    template <typename T> constexpr
    PROC allocate( isize count ) -> T*
    {
        T* result = nullptr;
        if (std::is_constant_evaluated() == false)
        {
            TYON_PRIMITIVE_POSIT_GOOD( count >= 0, "allocation count is negative" );
            i64 size_bytes = (sizeof(T) * count);
            result = allocate_raw( size_bytes, alignof(T) );
            new(result) T[count] {};
        }
        else
        {
            result = new T[count];
        }
        return result;
    }

    virtual raw_pointer allocate_raw( isize bytes, isize alignment = 1 ) PURE;
    PROC virtual allocate_raw_fast( i64 bytes, isize alignment = 1 ) -> raw_pointer PURE;
    PROC virtual allocate_relocate( void* reference, i64 bytes ) -> raw_pointer PURE;
    virtual void deallocate( void* address ) PURE;
    /** Clear all stored allocations and zero memory */
    virtual void blank_all() PURE;
    virtual allocator_info get_memory_statistics() PURE;
    virtual DESTRUCTOR ~i_allocator();
};
using i_memory_allocator = i_allocator;

/* Span-like fat pointer: carries size + producing allocator. */
template <typename T>
struct pointer
{
    using t_self = pointer<T>;
    T* data = nullptr;
    i64 size_ = 0;
    i_memory_allocator* allocator_ = nullptr;

    CONSTRUCTOR pointer() = default;

    TYON_CUDA_SHARED
    CONSTRUCTOR pointer( T* arg ) : data(arg), size_(1) {}

    explicit TYON_CUDA_SHARED
    CONSTRUCTOR pointer( T* arg, i64 count ) : data(arg), size_(count){}

    explicit TYON_CUDA_SHARED
    CONSTRUCTOR pointer( void* arg, i64 count = 1 ) : data((T*)arg), size_(count) {}

    explicit TYON_CUDA_SHARED
    COPY_CONSTRUCTOR pointer( const t_self& arg ) : data(arg.data), size_(arg.size_) {}

    TYON_CUDA_SHARED
    COPY_CONSTRUCTOR pointer( const std::nullptr_t& _arg ) : data(nullptr), size_(0) {}

    PROC operator= ( T* arg ) -> t_self& { data = arg; size_ = 1; return *this; }
    PROC operator= ( std::nullptr_t _arg ) -> t_self& { data = nullptr; size_ = 0; return *this; }

    TYON_CUDA_SHARED
    PROC operator* ()  -> T&
    {   TYON_PRIMITIVE_POSIT_GOOD( data != nullptr, "Dereferenced a null pointer" );
        return (*data);
    }

    TYON_CUDA_SHARED
    PROC operator-> () -> T*
    {   TYON_PRIMITIVE_POSIT_GOOD( data != nullptr, "Dereferenced a null pointer" );
        return (data);
    }

    TYON_CUDA_SHARED
    PROC operator[] ( i64 i ) -> T&
    {   return data[ clamp_range_i64(0, size_, i) ]; }

    PROC operator+ ( i64 arg ) const -> t_self
    {   t_self result = t_self { data + arg, size_ - arg };
        if (this->size_ < 0 || arg < 0)
        {   result.data = nullptr;
            result.size_ = 0;
        }
        return t_self {result};
    }

    PROC operator+ ( i32 arg ) const -> t_self { return (*this + i64(arg)); }
    PROC operator+= ( i64 arg ) const -> t_self& { return *this = (*this + arg); }

    PROC slicing_move( t_self& other, i64 offset, i64 new_size = 0 ) -> t_self
    {   T* address = this->data + offset;
        i64 final_size = 0;

        i64 desired_size = (new_size ? new_size : this->size_);
        i64 other_diff = (address - other.data);
        i64 distance_to_end = other.size_ - (other_diff + other.size_);

        bool address_within_other = (other_diff >= 0);
        bool range_left_of_end = (distance_to_end - desired_size) >= 0;

        final_size = distance_to_end;
        if (address_within_other == false || range_left_of_end == false)
        {   address = nullptr;
            final_size = 0;
        }

        return t_self { address, final_size };
    }

    PROC get() const -> T* { return data; }
    PROC size() const -> i64 { return size_; }
    operator T*() const { return data; }
    explicit operator void*() const { return data; }

    template <typename t_span> explicit
    operator t_span() const { return t_span{ this->data, this->size_ }; }

    operator bool() const { return (data && (size_ > 0)); }

    friend
    PROC operator== (const t_self& lhs, const t_self& rhs)-> bool
    {   return lhs.data == rhs.data; };

    friend
    PROC operator== (const t_self& lhs, std::nullptr_t) -> bool
    {   return lhs.data == nullptr; };

#ifdef __cpp_lib_span
    operator std::span<T>()
    {   return std::span<T> { data, size_ }; }
#endif
    PROC allocator() const -> i_allocator*
    {   return allocator_; }

    PROC allocator_set( i_allocator* arg ) -> void
    {   allocator_ = arg; }
};

/* Bump allocator over a fixed pool. NOTE: Non movable. */
template <isize pool_capacity>
struct primitive_allocator : i_allocator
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

    /* Pool is blank at construction/reset; no per-allocation zeroing. */
    PROC allocate( isize bytes, isize alignment, isize* i_offset ) -> void*
    {
        TYON_PRIMITIVE_POSIT_BAD( size_reserved < 0, "pool capacity is negative" );
        TYON_PRIMITIVE_POSIT_BAD( size_ < 0, "pool used is negative" );
        TYON_PRIMITIVE_POSIT_BAD( size_ > size_reserved, "pool used exceeds capacity" );
        TYON_PRIMITIVE_POSIT_BAD( bytes < 0, "byte request is negative" );
        TYON_PRIMITIVE_POSIT_BAD( alignment <= 0, "alignment must be positive" );
        TYON_PRIMITIVE_POSIT_GOOD( i_offset != nullptr, "offset out-param is null" );
        if (i_offset != nullptr) { *i_offset = -1; }
        isize advance = size_;
        isize remainder = advance % alignment;
        if (remainder != 0) { advance = advance + (alignment - remainder); }
        if (size_reserved - advance < bytes) { return nullptr; }
        void* pointer = static_cast<void*>( memory + advance );
        size_ = advance + bytes;
        *i_offset = advance;
        return pointer;
    }

    raw_pointer allocate_raw( isize bytes, isize alignment = 1 ) override
    {
        isize i_offset = -1;
        return raw_pointer( allocate( bytes, alignment, &i_offset ) );
    }

    PROC allocate_raw_fast( i64 bytes, isize alignment = 1 ) -> raw_pointer override
    {
        return allocate_raw( bytes, alignment );
    }

    PROC allocate_relocate( void* reference, i64 bytes ) -> raw_pointer override
    {
        if (reference == nullptr || bytes <= 0) { return {}; }
        raw_pointer result = allocate_raw( bytes, 1 );
        if (result)
        {
            std::memcpy( result.data, reference, static_cast<usize>( bytes ) );
        }
        return result;
    }

    void deallocate( void* pointer ) override
    {   (void)pointer; }

    void blank_all() override { reset(); }

    allocator_info get_memory_statistics() override { return {}; }

    /* Zeroes the whole pool and rewinds.
       NOTE: All pointers will be invalid after this. */
    PROC reset() -> void
    {
        std::memset( memory, 0, static_cast<usize>( size_reserved ) );
        size_ = 0;
    }
};

/* Owning array mirroring `tyon::array`. */
template <typename T>
struct primitive_array
{
    T* data = nullptr;
    isize size_reserved = 0;
    isize size_ = 0;
    /* Allocator that produced `data`, as in `pointer<T>::allocator_`
     * (`tachyon_library.h:1977`). Null = borrowed. */
    i_allocator* allocator_ = nullptr;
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
        i_allocator* tmp_allocator = lhs.allocator_;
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
        if (autofree)
        {
            for (isize i_element = 0; i_element < size_; ++i_element)
            {
                data[i_element].~T();
            }
            if (data != nullptr)
            {
                isize byte_amount = size_reserved * static_cast<isize>( sizeof( T ) );
                /* Elements destroyed; scrub raw storage. */
                std::memset( static_cast<void*>( data ), 0,
                    static_cast<usize>( byte_amount ) );
                if (allocator_ != nullptr)
                {   allocator_->deallocate( static_cast<void*>( data ) ); }
            }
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
    PROC change_allocation_impl( i_allocator* new_allocator,
        i_allocator* old_allocator, isize count ) -> bool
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
        if (item_size > 0 && count > (isize_max / item_size)) { return false; }
        TYON_PRIMITIVE_POSIT_GOOD( new_allocator != nullptr,
            "change_allocation with no recorded allocator" );
        void* pointer = new_allocator->allocate_raw( count * item_size,
            static_cast<isize>( alignof( T ) ) );
        if (pointer == nullptr) { return false; }
        T* fresh_data = static_cast<T*>( pointer );
        T* old_data = data;
        isize survive_size = size_;
        if (survive_size > count) { survive_size = count; }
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
            if (old_data != nullptr)
            {
                isize old_bytes = size_reserved * item_size;
                /* Old elements are already destroyed; scrub raw bytes. */
                std::memset( static_cast<void*>( old_data ), 0,
                    static_cast<usize>( old_bytes ) );
                if (old_allocator != nullptr)
                {   old_allocator->deallocate( static_cast<void*>( old_data ) ); }
            }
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
    PROC change_allocation( i_allocator* allocator, isize count ) -> bool
    {
        i_allocator* old_allocator = allocator_;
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
        if (size_after_push > size_reserved) { return false; }
        new( &data[size_] ) T( item );
        size_ = size_after_push;
        return true;
    }

    PROC push_tail( T&& item ) -> bool
    {
        isize size_after_push = size_ + 1;
        if (size_after_push > size_reserved) { return false; }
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
