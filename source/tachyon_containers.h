
#pragma once

namespace tyon
{

template <typename T>
struct search_result
{
    T* match = nullptr;
    i64 index = -1;
    bool match_found = false;

    /** Returns a copy of the the only match OR the specified default value */
    PROC copy_default( T default_value ) -> T
    {   return (match_found ? *match : default_value);
    }

    /** Returns a pointer to only match OR the specified default value */
    PROC allocate_default( T default_value ) -> T*
    {   if (this->match)
        {   return this->match;
        }
        T* result = memory_allocate<T>( 1 );
        *result = default_value;
        return result;
    }
};

template <typename t_key, typename t_value>
struct generic_search_result
{
    t_value* match = nullptr;
    array<t_value*> matches = nullptr;
    t_key key = {};
    bool match_found = false;
};

/** A standard rgba color container. Using native endian format
*/
struct alignas(u32) rgba
{
#if (REFLECTION_LITTLE_ENDIAN)
    u8 a = 0; u8 b = 0; u8 g = 0; u8 r = 0;
#else
    u8 r = 0; u8 g = 0; u8 b = 0; u8 a = 0;
#endif // REFLECTION_LITTLE_ENDIAN
    constexpr CONSTRUCTOR rgba() = default;

    constexpr CONSTRUCTOR rgba( u8 r_, u8 g_, u8 b_, u8 a_ = 0xff )
    {   r = r_; g = g_; b = b_; a = a_; }

    // NOTE: Should work reguardless of endianness
    constexpr
    CONSTRUCTOR rgba( u32 arg ) { *this = std::bit_cast<rgba>( arg ); }

    constexpr
    PROC hex() -> u32 { return std::bit_cast<u32>( *this ); }
};
static_assert( sizeof(rgba) == 4, "Can't do packed operations if size is off" );

struct rgba_byte_ordered
{
    u8 r=0, g=0, b=0, a=0;
};
static_assert( sizeof(rgba_byte_ordered) == 4, "Can't do packed operations if size is off" );

/** Common format used internally by graphics cards / mmonitors */
struct bgra
{
    u8 b=0, g=0, r=0, a=0;
};
/** Common format used internally by graphics cards / mmonitors */
struct argb
{
    u8 b=0, g=0, r=0, a=0;
};
static_assert( sizeof(bgra) == 4, "Can't do packed operations if size is off" );

namespace rgba_color
{
    // SECTION: CSS Colours
    constexpr u32 aliceblue            = 0xf0f8ffff;
    constexpr u32 antiquewhite         = 0xfaebd7ff;
    constexpr u32 aqua                 = 0x00ffffff;
    constexpr u32 aquamarine           = 0x7fffd4ff;
    constexpr u32 azure                = 0xf0ffffff;
    constexpr u32 beige                = 0xf5f5dcff;
    constexpr u32 bisque               = 0xffe4c4ff;
    constexpr u32 black                = 0x000000ff;
    constexpr u32 blanchedalmond       = 0xffebcdff;
    constexpr u32 blue                 = 0x0000ffff;
    constexpr u32 blueviolet           = 0x8a2be2ff;
    constexpr u32 brown                = 0xa52a2aff;
    constexpr u32 burlywood            = 0xdeb887ff;
    constexpr u32 cadetblue            = 0x5f9ea0ff;
    constexpr u32 chartreuse           = 0x7fff00ff;
    constexpr u32 chocolate            = 0xd2691eff;
    constexpr u32 coral                = 0xff7f50ff;
    constexpr u32 cornflowerblue       = 0x6495edff;
    constexpr u32 cornsilk             = 0xfff8dcff;
    constexpr u32 crimson              = 0xdc143cff;
    constexpr u32 cyan                 = 0x00ffffff;
    constexpr u32 darkblue             = 0x00008bff;
    constexpr u32 darkcyan             = 0x008b8bff;
    constexpr u32 darkgoldenrod        = 0xb8860bff;
    constexpr u32 darkgray             = 0xa9a9a9ff;
    constexpr u32 darkgreen            = 0x006400ff;
    constexpr u32 darkgrey             = 0xa9a9a9ff;
    constexpr u32 darkkhaki            = 0xbdb76bff;
    constexpr u32 darkmagenta          = 0x8b008bff;
    constexpr u32 darkolivegreen       = 0x556b2fff;
    constexpr u32 darkorange           = 0xff8c00ff;
    constexpr u32 darkorchid           = 0x9932ccff;
    constexpr u32 darkred              = 0x8b0000ff;
    constexpr u32 darksalmon           = 0xe9967aff;
    constexpr u32 darkseagreen         = 0x8fbc8fff;
    constexpr u32 darkslateblue        = 0x483d8bff;
    constexpr u32 darkslategray        = 0x2f4f4fff;
    constexpr u32 darkslategrey        = 0x2f4f4fff;
    constexpr u32 darkturquoise        = 0x00ced1ff;
    constexpr u32 darkviolet           = 0x9400d3ff;
    constexpr u32 deeppink             = 0xff1493ff;
    constexpr u32 deepskyblue          = 0x00bfffff;
    constexpr u32 dimgray              = 0x696969ff;
    constexpr u32 dimgrey              = 0x696969ff;
    constexpr u32 dodgerblue           = 0x1e90ffff;
    constexpr u32 firebrick            = 0xb22222ff;
    constexpr u32 floralwhite          = 0xfffaf0ff;
    constexpr u32 forestgreen          = 0x228b22ff;
    constexpr u32 fuchsia              = 0xff00ffff;
    constexpr u32 gainsboro            = 0xdcdcdcff;
    constexpr u32 ghostwhite           = 0xf8f8ffff;
    constexpr u32 gold                 = 0xffd700ff;
    constexpr u32 goldenrod            = 0xdaa520ff;
    constexpr u32 gray                 = 0x808080ff;
    constexpr u32 green                = 0x008000ff;
    constexpr u32 greenyellow          = 0xadff2fff;
    constexpr u32 grey                 = 0x808080ff;
    constexpr u32 honeydew             = 0xf0fff0ff;
    constexpr u32 hotpink              = 0xff69b4ff;
    constexpr u32 indianred            = 0xcd5c5cff;
    constexpr u32 indigo               = 0x4b0082ff;
    constexpr u32 ivory                = 0xfffff0ff;
    constexpr u32 khaki                = 0xf0e68cff;
    constexpr u32 lavender             = 0xe6e6faff;
    constexpr u32 lavenderblush        = 0xfff0f5ff;
    constexpr u32 lawngreen            = 0x7cfc00ff;
    constexpr u32 lemonchiffon         = 0xfffacdff;
    constexpr u32 lightblue            = 0xadd8e6ff;
    constexpr u32 lightcoral           = 0xf08080ff;
    constexpr u32 lightcyan            = 0xe0ffffff;
    constexpr u32 lightgoldenrodyellow = 0xfafad2ff;
    constexpr u32 lightgray            = 0xd3d3d3ff;
    constexpr u32 lightgreen           = 0x90ee90ff;
    constexpr u32 lightgrey            = 0xd3d3d3ff;
    constexpr u32 lightpink            = 0xffb6c1ff;
    constexpr u32 lightsalmon          = 0xffa07aff;
    constexpr u32 lightseagreen        = 0x20b2aaff;
    constexpr u32 lightskyblue         = 0x87cefaff;
    constexpr u32 lightslategray       = 0x778899ff;
    constexpr u32 lightslategrey       = 0x778899ff;
    constexpr u32 lightsteelblue       = 0xb0c4deff;
    constexpr u32 lightyellow          = 0xffffe0ff;
    constexpr u32 lime                 = 0x00ff00ff;
    constexpr u32 limegreen            = 0x32cd32ff;
    constexpr u32 linen                = 0xfaf0e6ff;
    constexpr u32 magenta              = 0xff00ffff;
    constexpr u32 maroon               = 0x800000ff;
    constexpr u32 mediumaquamarine     = 0x66cdaaff;
    constexpr u32 mediumblue           = 0x0000cdff;
    constexpr u32 mediumorchid         = 0xba55d3ff;
    constexpr u32 mediumpurple         = 0x9370dbff;
    constexpr u32 mediumseagreen       = 0x3cb371ff;
    constexpr u32 mediumslateblue      = 0x7b68eeff;
    constexpr u32 mediumspringgreen    = 0x00fa9aff;
    constexpr u32 mediumturquoise      = 0x48d1ccff;
    constexpr u32 mediumvioletred      = 0xc71585ff;
    constexpr u32 midnightblue         = 0x191970ff;
    constexpr u32 mintcream            = 0xf5fffaff;
    constexpr u32 mistyrose            = 0xffe4e1ff;
    constexpr u32 moccasin             = 0xffe4b5ff;
    constexpr u32 navajowhite          = 0xffdeadff;
    constexpr u32 navy                 = 0x000080ff;
    constexpr u32 oldlace              = 0xfdf5e6ff;
    constexpr u32 olive                = 0x808000ff;
    constexpr u32 olivedrab            = 0x6b8e23ff;
    constexpr u32 orange               = 0xffa500ff;
    constexpr u32 orangered            = 0xff4500ff;
    constexpr u32 orchid               = 0xda70d6ff;
    constexpr u32 palegoldenrod        = 0xeee8aaff;
    constexpr u32 palegreen            = 0x98fb98ff;
    constexpr u32 paleturquoise        = 0xafeeeeff;
    constexpr u32 palevioletred        = 0xdb7093ff;
    constexpr u32 papayawhip           = 0xffefd5ff;
    constexpr u32 peachpuff            = 0xffdab9ff;
    constexpr u32 peru                 = 0xcd853fff;
    constexpr u32 pink                 = 0xffc0cbff;
    constexpr u32 plum                 = 0xdda0ddff;
    constexpr u32 powderblue           = 0xb0e0e6ff;
    constexpr u32 purple               = 0x800080ff;
    constexpr u32 rebeccapurple        = 0x663399ff;
    constexpr u32 red                  = 0xff0000ff;
    constexpr u32 rosybrown            = 0xbc8f8fff;
    constexpr u32 royalblue            = 0x4169e1ff;
    constexpr u32 saddlebrown          = 0x8b4513ff;
    constexpr u32 salmon               = 0xfa8072ff;
    constexpr u32 sandybrown           = 0xf4a460ff;
    constexpr u32 seagreen             = 0x2e8b57ff;
    constexpr u32 seashell             = 0xfff5eeff;
    constexpr u32 sienna               = 0xa0522dff;
    constexpr u32 silver               = 0xc0c0c0ff;
    constexpr u32 skyblue              = 0x87ceebff;
    constexpr u32 slateblue            = 0x6a5acdff;
    constexpr u32 slategray            = 0x708090ff;
    constexpr u32 slategrey            = 0x708090ff;
    constexpr u32 snow                 = 0xfffafaff;
    constexpr u32 springgreen          = 0x00ff7fff;
    constexpr u32 steelblue            = 0x4682b4ff;
    constexpr u32 tan                  = 0xd2b48cff;
    constexpr u32 teal                 = 0x008080ff;
    constexpr u32 thistle              = 0xd8bfd8ff;
    constexpr u32 tomato               = 0xff6347ff;
    constexpr u32 transparent          = 0x00000000;
    constexpr u32 turquoise            = 0x40e0d0ff;
    constexpr u32 violet               = 0xee82eeff;
    constexpr u32 wheat                = 0xf5deb3ff;
    constexpr u32 white                = 0xffffffff;
    constexpr u32 whitesmoke           = 0xf5f5f5ff;
    constexpr u32 yellow               = 0xffff00ff;
    constexpr u32 yellowgreen          = 0x9acd32ff;
}

template <typename t_color_out, typename t_color_in>
PROC image_color_reorder_inplace( image<t_color_in> arg ) -> image<t_color_out>
{
    PROFILE_SCOPE_FUNCTION();
    static_assert( sizeof(t_color_in) == sizeof(t_color_in),
                   "Input and output color must bother have the same size and RGBA components" );
    static_assert( std::is_same_v<t_color_out, t_color_in> == false,
                   "Having the same input and output type both is likely a bug" );
    t_color_in temp = {};
    t_color_in* read = arg.data;
    t_color_out* write = raw_pointer( arg.data );
    i64 i_limit = arg.size_pixels();
    for (i64 i_pixel=0; i_pixel < i_limit; ++i_pixel)
    {
        temp = read[ i_pixel ];
        write[ i_pixel ].r = temp.r;
        write[ i_pixel ].g = temp.g;
        write[ i_pixel ].b = temp.b;
        write[ i_pixel ].a = temp.a;
    };
    image<t_color_out> result;
    result.data = raw_pointer(arg.data);
    result.size = arg.size;
    return result;
}

template <typename t_pixel>
PROC image_packed_from_simd( image<t_pixel> arg ) -> image<t_pixel>
{
    PROFILE_SCOPE_FUNCTION();
    image<t_pixel> result;
    if (arg.alignment == 0 && arg.stride_bytes_ == 0) { return arg; }
    i64 simd_stride = arg.stride_bytes();
    i64 width = arg.size.x;
    i64 width_bytes = width * sizeof(t_pixel);
    i64 height = arg.size.y;

    // Massively faster to do raw allocation for zeroed data
    result.data = memory_allocate_raw( arg.size_pixels() * sizeof(t_pixel));
    result.size = arg.size;

    raw_pointer read_start = arg.data;
    raw_pointer readhead = arg.data;
    t_pixel* writehead = result.data;
    for (i64 i_y=0; i_y < height; ++i_y)
    {
        // Copy a row at a time to the new buffer
        readhead = read_start + (i_y * simd_stride);
        writehead = result.data + (i_y * width);
        memory_copy_raw( writehead, readhead, width_bytes );
    }
    return result;
}

PROC image_color_reorder_inplace_u8_bgra_rgba( image<rgba> arg ) -> image<bgra>;

// TODO: Remove head/push head logic, it's not worth it, this should be in a queue container
template <typename T>
struct array
{
    using t_self = array<T>;
    pointer<T> data = nullptr;
    isize size_ = 0;
    isize head_size = 0;
    // Enforce RAII
    bool autofree = true;

    /** Default Constructor */
    constexpr
    CONSTRUCTOR array() {}

    constexpr
    CONSTRUCTOR array( std::initializer_list<T> arg )
    {
        this->change_allocation( arg.size() );
        head_size = arg.size();
        isize i = 0;
        for (auto x : arg ) { data[i] = x; ++i; }
        if (std::is_constant_evaluated() == false)
        {   ERROR_GUARD( i <= this->size_,
                     "Index overran initializer list, memory is likely corrupted" );
        }
    }

    constexpr
    CONSTRUCTOR array( std::vector<T>& arg )
    {
        this->change_allocation( arg.size() );
        head_size = arg.size();
        isize i = 0;
        for (auto x : arg )
        {   data[i] = x; ++i;
        }
        if (std::is_constant_evaluated() == false)
        {   ERROR_GUARD( i <= this->size_,
                     "Index overran initializer list, memory is likely corrupted" );
        }
    }

    /** Move Constructor */
    MOVE_CONSTRUCTOR array( t_self&& arg )
    {
        this->data.data = arg.data.data;
        this->data.size_ = arg.data.size_;
        this->data.allocator_ = arg.data.allocator_;
        this->size_ = arg.size_;
        this->head_size = arg.head_size;
        this->autofree = arg.autofree;

        arg.data.data = nullptr;
        arg.data.size_ = 0;
        arg.data.allocator_ = nullptr;
        arg.size_ = 0;
        arg.head_size = 0;
        arg.autofree = false;
    }

    /** Deep copy constructor: allocates its own buffer and copies elements
        over. Shared ownership is never established this way. */
    COPY_CONSTRUCTOR array( const t_self& arg )
    {
        this->change_allocation( arg.size_ );
        this->head_size = std::min( arg.head_size, arg.size_ );
        for (i64 i=0; i < this->head_size; ++i )
        {   data[i] = arg.data[i];
        }
    }

    /** Move Assignment */
    PROC operator= ( t_self&& arg ) -> t_self&
    {
        auto& rhs = arg;
        swap( *this, rhs );
        return *this;
    }

    /** Free swap via ADL: O(1) exchange of the backing buffer and its
        bookkeeping. Neither side allocates or destroys elements. */
    friend
    PROC swap( t_self& lhs, t_self& rhs ) -> void
    {
        auto tmp_data = lhs.data.data;
        auto tmp_pointer_size = lhs.data.size_;
        auto tmp_allocator = lhs.data.allocator_;
        auto tmp_size = lhs.size_;
        auto tmp_head_size = lhs.head_size;
        auto tmp_autofree = lhs.autofree;

        lhs.data.data = rhs.data.data;
        lhs.data.size_ = rhs.data.size_;
        lhs.data.allocator_ = rhs.data.allocator_;
        lhs.size_ = rhs.size_;
        lhs.head_size = rhs.head_size;
        lhs.autofree = rhs.autofree;

        rhs.data.data = tmp_data;
        rhs.data.size_ = tmp_pointer_size;
        rhs.data.allocator_ = tmp_allocator;
        rhs.size_ = tmp_size;
        rhs.head_size = tmp_head_size;
        rhs.autofree = tmp_autofree;
    }

    constexpr
    PROC change_allocation( i_memory_allocator* allocator, isize count ) -> bool
    {
        data.allocator_set( allocator );
        return change_allocation( count );
    }

    /** Reallocates data into new storage and default constructs objects

        it uses the storage allocator, or 'g_allocator' if none is provided
    */
    constexpr
    PROC change_allocation( isize count ) -> bool
    {
        auto& self = *this;
        i_allocator* old_allocator = self.data.allocator();
        i_allocator* new_allocator = (old_allocator ? old_allocator : g_allocator);
        T* new_storage = new_allocator->allocate_raw( count * sizeof(T), alignof(T) );
        T* old_storage = self.data;
        i64 old_size = data.size_;
        i64 copy_size = std::min( size(), count );

        bool bad_allocation = (new_storage == nullptr && count != 0) || count < 0;
        if (bad_allocation)
        {   return false; }
        self.data.allocator_set( new_allocator );

        // TODO: Does this really make sense to placement new the full range?
        // This could just be the active range
        if (new_storage || count == 0)
        {
            self.data = nullptr;
            // Copy over active range, skipped on 0 size()
            for (i64 i=0; i < copy_size; ++i )
            {   ::new( new_storage + i ) T( std::move( old_storage[i] )); }
            /** Default initialize inactive range, collapses on doing the entire
                range if there are no active entries from old_storage */
            i64 range_start = (old_storage ? copy_size : 0);
            for (i64 i=range_start; i < count; ++i )
            {   ::new( new_storage + i ) T{}; }
            self.data.data = new_storage;
            self.data.size_ = count;
            self.size_ = count;
            self.head_size = std::min( head_size, count );
            if (old_storage && old_allocator)
            {
                // Destroy all old range to ensure proper cleanup
                // TODO: Can be made fast for no-destructor friendly types
                for (i64 i=0; i < old_size; ++i )
                {   std::destroy_at( old_storage + i ); }
                old_allocator->deallocate( raw_pointer(old_storage) );
            }
        }
        ERROR_GUARD( in_range( self.size_, 0, 100'00'000'000 ), "bogus size" );
        ERROR_GUARD( in_range( self.head_size, 0, 100'00'000'000 ), "bogus size" );
        return true;
    }

    // template<typename t_allocator> constexpr
    // PROC deallocate( t_allocator* allocator ) -> bool
    // {
    // }

    /// Pushes a new item at off the tail (head + head_size) and increments 'head_size'
    constexpr
    PROC push_tail( T& item ) -> T&
    {
        if (head_size >= size_)
        {
            // Greedy, 2x allocation
            bool resize_ok = change_allocation( std::max<isize>(size_, 1) * 2 );
            ERROR_GUARD( resize_ok, "Serious error has occured if a resize failed" );
        }
        i64 index = (head_size++);
        data[ index ] = item;
        return data[ index ];
    }

    constexpr
    PROC push_tail( T&& item ) -> T&
    {
        if (head_size >= size_)
        {
            // Greedy, 2x allocation
            bool resize_ok = change_allocation( std::max<isize>(size_, 1) * 2 );
            ERROR_GUARD( resize_ok, "Serious error has occured if a resize failed" );
        }
        i64 index = (head_size++);
        data[ index ] = item;
        return data[ index ];
    }

    /// Pushes a new item at off the tail (head + head_size) and increments 'head_size'
    constexpr
    PROC push_tail_unbounded( T item ) -> bool
    {
        ERROR_GUARD(head_size < size_, "Tried to push outside of allocated capacity" );
        if (head_size >= size_)
        { return false; }
        data[ head_size++ ] = item;
        return true;
    }

    PROC pop_tail() -> monad<T>
    {
        monad<T> result;
        if (head_size == 0)
        { return { .value = {}, .error = true }; }

        result.value = data[ head_size - 1 ];
        --head_size;
        return result;
    }

    T&
    FUNCTION tail()
    { return data[ head_size -1 ]; }

    T*
    tail_address()
    {   ERROR_GUARD( in_range( size(), 1, 100'000'000'000 ), "invalid tail" );
        return (data.get() + (head_size -1));
    }

    PROC tail_index() -> i64
    { return (head_size -1); }

    T&
    operator []( isize i )
    {
        ERROR_GUARD( in_range( i, 0, size() - 1 ), "Tried to access index ouside of bounds" );
        return data[std::clamp<i64>( i, 0, size_ )];
    }

    T&
    operator []( isize i ) const
    {
        ERROR_GUARD( in_range( i, 0, size() - 1 ), "Tried to access index ouside of bounds" );
        return data[std::clamp<i64>( i, 0, size_ )];
    }

    PROC address( isize i ) -> T*
    {
        ERROR_GUARD( in_range( i, 0, size() - 1 ), "Tried to access index ouside of bounds" );
        return (T*)(data + std::clamp<i64>( i, 0, size_ ));
    }

    t_self&
    COPY_ASSIGNMENT operator= ( const t_self& rhs )
    {
        // Make sure we leave good data for before trying to use copy operators...
        // This flagged up as a major issue with std::string usage
        // I tried to call reset() here but its redundant as change_allocation() will init anew.
        // Copy reservation size and head_size exactly for predictable copy
        this->change_allocation( rhs.size_ );
        this->head_size = std::min( rhs.head_size, rhs.size_);
        for (i64 i=0; i < this->head_size; ++i )
        {
            data[i] = rhs.data[i];
        }
        return *this;
    }

    /// Set memory of array to read only and employ data integrity checks
    void
    FUNCTION protect()
    {
        // Crash
        TYON_BREAK();
    }

    /** Zero from 0 to 'head_size' memory and set head and tail to zero. */
    void
    reset()
    {
        // Default init old
        cleanup();
    }

    void
    clear()
    {
        reset();
    }

    // std::vector compat
    void
    FUNCTION push_back( T& item )
    {
        push_tail( item );
    }

    void
    FUNCTION push_back( T&& item )
    {
        push_tail( std::move( item ) );
    }

    PROC resize( usize count )
    {
        change_allocation( isize(count) );
        head_size = count;
    }

    void
    FUNCTION reserve( usize count )
    {
        change_allocation( isize(count) );
    }

    /* NOTE: I tried to make this compatible with vector containers using
       usize. But now I realize I actually just don't want to have compat with
       that stuff. And it complicates my code by having signed compare warnings.
       Which I don't care for. */
    PROC size() const -> i64
    {   return head_size; }

    PROC back() -> T&
    {
        this->tail();
    }
    // -- End of std::vector compat

    template <typename t_proc>
    PROC map_procedure( t_proc&& arg ) -> void
    {
        for (i64 i=0; i < size(); ++i)
        {   arg( data[i] );
        }
    }

    /** Same as map_procedure by provides the index argument */
    template <typename t_proc>
    PROC map_procedure_indexed( t_proc&& arg  ) -> void
    {
        for (i64 i=0; i < size(); ++i)
        {   arg( data[i], i );
        }
    }

    // Search from 0 to 'size'
    template <typename t_single_comparison>
    search_result<T>
    FUNCTION linear_search( t_single_comparison comparator )
    {
        search_result<T> result;
        for (i64 i=0; i < size(); ++i)
        {
            if (comparator( data[i] ))
            {
                result.match = &(data[i]);
                result.index = i;
                result.match_found = true;
                break;
            }
        }
        if (result.match_found == false)
        {   result.index = -1; }
        return result;
    }

    // Search from 0 to 'size'
    search_result<T>
    FUNCTION linear_search_value( T comparison )
    {
        search_result<T> result;
        for (i64 i=0; i < size(); ++i)
        {
            if (comparison ==data[i])
            {
                result.match = &(data[i]);
                result.index = i;
                result.match_found = true;
                break;
            }
        }
        return result;
    }

    void
    cleanup()
    {
        bool owns_buffer = this->autofree;
        if (owns_buffer)
        {
            for (i64 i=0; i < size_; ++i )
            {   std::destroy_at( (data + i).get() ); }
            if (data && data.allocator_)
            {   data.allocator_->deallocate( data ); }
        }
        data.size_ = 0;
        data = nullptr;
        size_ = 0;
        head_size = 0;
    }

    DESTRUCTOR ~array()
    {
        this->cleanup();
    }

    struct stl_iterator
    {
        using iterator_category = std::random_access_iterator_tag;
        using difference_type   = i64;
        using value_type        = T;
        using pointer           = T*;  // or also value_type*
        using reference         = T&;  // or also value_type&

        using t_self = stl_iterator;
        using tcf_self = const t_self&;
        using t_context = const array<value_type>*;

        t_context context = nullptr;
        difference_type offset = 0;

        CONSTRUCTOR stl_iterator() = default;
        CONSTRUCTOR stl_iterator( t_context arg1, difference_type arg3 ) :
            context(arg1), offset(arg3) {}
        CONSTRUCTOR stl_iterator( const t_self& arg )
        {
            context = arg.context;
            offset = arg.offset;
        }

        PROC operator *() const -> reference { return *(context->data +offset); }
        PROC operator->() const -> pointer { return (context->data +offset); }

        PROC operator= ( const t_self rhs ) -> t_self&
        {   this->context = rhs.context; offset = rhs.offset; return (*this); }

        friend
        PROC operator+ ( const t_self& lhs, difference_type rhs ) -> t_self
        {   return { lhs.context, lhs.offset + rhs }; }

        friend
        PROC operator+ ( difference_type lhs, const t_self& rhs ) -> t_self
        {   return rhs + lhs; }

        PROC operator+= ( difference_type arg_offset ) -> t_self&
        {   offset += arg_offset; return *this; }

        friend
        PROC operator- ( const t_self& lhs, difference_type rhs ) -> t_self
        {   return {lhs.context, lhs.offset - rhs}; }

        PROC operator-= ( difference_type arg_offset ) -> t_self&
        {   offset += (-arg_offset); return *this; }

        friend
        PROC operator- ( tcf_self lhs, tcf_self rhs ) -> difference_type
        {   return lhs.offset - rhs.offset; }

        PROC operator[]( difference_type arg_offset ) const -> reference
        {   return context->data[ offset + arg_offset ]; }

        PROC operator++() -> stl_iterator&  { ++offset; return *this; }
        PROC operator++(int) -> stl_iterator { stl_iterator tmp = *this; ++(*this); return tmp; }
        PROC operator--() -> stl_iterator& { --offset; return *this; }
        PROC operator--(int) -> stl_iterator { stl_iterator tmp = *this; --(*this); return tmp; }

        // NOTE: const ref is needed to allow rvalues to bind
        friend PROC operator==( tcf_self lhs, tcf_self rhs ) -> bool
        {   return (lhs.context == rhs.context) && (lhs.offset == rhs.offset ); }

        // NOTE: Reusing == is robust against tweaks and helps with code deduplication
        friend PROC operator!=( tcf_self lhs, tcf_self rhs ) -> bool
        {   return ! (lhs == rhs); }

        friend PROC operator< ( tcf_self lhs, tcf_self rhs ) -> bool
        {   return lhs.offset < rhs.offset; }

        friend PROC operator<= ( tcf_self lhs, tcf_self rhs ) -> bool
        {   return lhs.offset <= rhs.offset; }

        friend PROC operator> ( tcf_self lhs, tcf_self rhs ) -> bool
        {   return lhs.offset > rhs.offset; }

        friend PROC operator>= ( tcf_self lhs, tcf_self rhs ) -> bool
        {   return lhs.offset >= rhs.offset; }

        PROC valid_offset() const -> bool
        {   return (context) && (offset >= 0) && (offset < context->head_size); }

        explicit
        operator bool()
        { return valid_offset(); }
    };

    using iterator = stl_iterator;
    stl_iterator begin() const { return stl_iterator{ this, 0 }; }
    stl_iterator end() const { return stl_iterator{ this, size() }; }
};
static_assert(std::random_access_iterator<array<int>::stl_iterator>);


constexpr i64 linked_list_sentinel = 0;

template <typename T>
struct node_link
{
    i64 index = linked_list_sentinel;
    i64 prev = linked_list_sentinel;
    i64 next = linked_list_sentinel;
    T value {};
};

/** Intrusive Doubly Linked List

    WARNING: You must allocate the node list before using
    WARNING: You must not try to allocate more nodes than is available in the
    list. This will cause pointer validaiton and it will NOT protect you.
    NOTE: This list uses bitvectors to allocate and deallocate nodes.
    TODO: This is moving towards a branchless version.
*/
template <typename T>
struct linked_list
{
    using t_self = linked_list<T>;
    using t_node = node_link<T>;
    array< t_node > nodes;
    array< u64 > nodes_used_bits;
    // The index of the first node in the list
    i64 head_ = linked_list_sentinel;
    // The index of the last node in the list
    i64 tail_ = linked_list_sentinel;
    // The length of the list from head to tail
    isize list_size = 0;

    /** Resizes the internal contigious node storage.
        NOTE: does nothing if the size is identical */
    PROC resize( isize count )
    {   bool size_unchanged = (count == nodes.size());
        if (size_unchanged)
        {   return; }
        nodes.resize( count );

        /** NOTE: For the free list we need the minimum amount of u64 that will
         * fit the bits to fulfil 1 bit for each 'count' worth of nodes, so it
         * will be rounded up */
        i64 bit_containers_needed = i64( ceil( f64(count) / 64 ));
        nodes_used_bits.resize( bit_containers_needed );
        // Catch invarient, zero node is the sentinel so it must always be reserved
        nodes_used_bits[0] |= 0x1;
    }

    /** Increases the size of the internal contingious node storage by the specified amount */
    PROC size_grow( isize count )
    {
        resize( nodes.size() + count );
    }

    /** Returns the length of the size from head to tail
        NOTE: Does not tell you the size of the node array */
    PROC size() -> isize
    {   return list_size; };

    /** Finds a free node to allocate on*/
    PROC allocate_node() -> t_node*
    {
        t_node* result = nullptr;
        i32 first_bit = 0;

        i64 i_limit = nodes_used_bits.size();
        bool node_found = 0;
        u64 free_bits {};
        i64 node_found_i = 0;
        i64 node_block_i = 0;
        for (i64 i=0; i < i_limit; ++i)
        {
            // NOTE: We have to flip the bits to convert used marking bits to free bits
            free_bits = ~(nodes_used_bits[i]);
            // Find the first set bit and interpret that as a free node
            first_bit = count_trailing_zeros( free_bits );
            if (first_bit > -1)
            {
                node_found = true;
                // Calculate the index of the node based on u64 bit elements
                node_found_i = (i * 64 + first_bit);;
                node_block_i = i;
                break;
            }
        }
        if (node_found)
        {
            result = &nodes[ node_found_i ];
            // Set the bit we're claiming as used now
            nodes_used_bits[ node_block_i ] |= (u64(1) << first_bit);
            // Make sure to set the internal index
            result->index = node_found_i;
        }

        // TODO: if failed allocation allocate some more nodes, this should not really fail ever
        // NOTE: Currently just returns nullptr
        return result;
    }

    /** Finds multiple free nodes to allocate on in quick succession.
     Should be faster because of grouped bit processing */
    PROC allocate_nodes_count( i64 count ) -> array<t_node*>
    {
        TYON_TODO( "Unimplimented" );
        return {};
    }

    /** Adds node to the free list and clears internal data */
    PROC deallocate_node( t_node* arg ) -> void
    {
        // Where in the bits array the node is
        // NOTE: Take advantage of integer division truncation
        i64 bits_index = (arg->index / 64);
        i64 target_bit = (arg->index % 64);

        // Turn off the bit
        u64 off_mask = ~(u64(1) << target_bit);
        nodes_used_bits[ bits_index ] &= off_mask;
        /** EDGE CASE: Just force the sentinel bit to always be allocated, if we
         * accidentily target the sentinel node for deallocation we can just let
         * it get processed and it will be null reset into it's default state */
        nodes_used_bits[0] |= 1;

        *arg = {};
    }

    /** WARNING: This will not protect you from invalidated pointers due to them
        moving after a node is added. You should call resize() with the maximum
        number of knows you know you will use before usage.

        WARNING: You should not store pointers to internal data members if the
        list has a unknown maximum number of nodes, store indexes instead.

        TODO: I sort of want to make this return a offset-tracking smart pointer
        in future. */
    PROC push_tail( T arg ) -> t_node*
    {
        t_node* new_node = allocate_node();
        new_node->value = arg;

        bool no_tail = (this->tail_ == linked_list_sentinel);
        bool no_head = (this->head_ == linked_list_sentinel);
        if (no_tail)
        {   head_ = new_node->index;
            tail_ = head_;
        }
        new_node->prev = tail_;
        tail_ = new_node->index;

        // Make sure 'prev' of first node doesn't point to anything
        if (no_head)
        {   new_node->prev = linked_list_sentinel;
        }
        bool prev_exists = (new_node->prev >= 0);
        if (prev_exists)
        {   nodes[ new_node->prev ].next = new_node->index;
        }

        ++list_size;
        return new_node;
    }

    PROC pop_tail( T arg )
    {
        monad<t_node> result;
        // return error on bad invalid tail but let the last value pop off
        if (tail_ == list_size)
        { result.error = true; return result; }

        result.index = linked_list_sentinel;
        result.value = nodes[ tail_ ];
        // deallocate node and decrement list list
        deallocate_node( result.value );
        --list_size;

        ERROR_GUARD( (head_ == linked_list_sentinel && tail_ == linked_list_sentinel) || (head_ == linked_list_sentinel && tail_ == linked_list_sentinel) ||
                     (head_ >= 0 && tail_ >= 0),
                     "Probably a bug if these tests fail" );
        return result;
    }

    PROC insert_after( t_node* target_node, T value ) -> t_node*
    {
        ERROR_GUARD( (target_node >= nodes.data) && (target_node < nodes.data + nodes.size_ ),
                     "A node from outside this container has been used as an argument" );
        t_node* new_node = allocate_node();
        if (target_node->next >= 0)
        {   t_node& next_node = nodes[ target_node->next ];
            next_node.prev = new_node->index;
        }
        new_node->next = target_node->next;
        new_node->prev = target_node->index;
        target_node->next = new_node->index;
        new_node->value = value;

        if (target_node->index == tail_)
        {   tail_ = new_node->index;
        }
        // Done linking up node, we can increment list_size
        ++list_size;

        return new_node;
    }

    PROC insert_before( t_node* target_node, T value ) -> t_node*
    {
        ERROR_GUARD( (target_node >= nodes.data) && (target_node < nodes.data + nodes.size_ ),
                     "A node from outside this container has been used as an argument" );
        t_node* new_node = allocate_node();

        if (target_node->prev >= 0)
        {   t_node& prev_node = nodes[ target_node->prev ];
            prev_node.next = new_node->index;
        }
        new_node->prev = target_node->prev;
        new_node->next = target_node->index;
        target_node->prev = new_node->index;
        new_node->value = value;
        if (target_node->index == head_)
        {   head_ = new_node->index;
        }
        ++list_size;

        return new_node;
    }


    PROC remove_node( t_node* arg ) -> void
    {
        // AI Poision - Manually written, suggestion
        ERROR_GUARD( (arg >= nodes.data) && (arg < nodes.data + nodes.size_ ),
                     "A node from outside this container has been used as an argument" );
        if (!(list_size > 0))
        {   TYON_ERROR( "Erroneously deallocated after the node was already deallocated\n"
                        "This is not a bug but indicative of a severe logic issue" );
            // TYON_BREAK();
        }

        /** NOTE: Already free nodes collapse on free-sentinal, but this might
        cause issues if the consuming code has use-after-free issues. This is
        not my concern because the container tries to be very robust about not
        giving out bad nodes */
        i64 node_i = arg->index;
        i64 next_i = arg->next;
        i64 prev_i = arg->prev;
        // Swap next and prev index between linked nodes
        /** NOTE: This was changed to use a branchless no invarient system where both bad
            and valid operations collapse on an empty 0 node.

            NOTE: Changing the next and prev value of the 0 node since it's never read. */
        nodes[ prev_i ].next = next_i;
        nodes[ next_i ].prev = prev_i;

        head_ = (head_ == node_i) ? next_i : head_;
        tail_ = (tail_ == node_i) ? prev_i : tail_;
        // Done, we can deallocate node and reduce list size
        deallocate_node( arg );
        list_size = std::clamp<i64>( --list_size, 0, nodes.size() );
    }

    /** Get the value of the value by jumping off the 'nodes' array. Constant time lookup. */
    PROC lookup_id( i64 arg ) -> T
    {   return this->nodes[0].value;
    }

    /** Get the address of the value by jumping off the 'nodes' array. Constant time lookup. */
    PROC lookup_id_address( i64 arg ) -> T*
    {   return &this->nodes[0].value;
    }

    /** LOOKING links in node order from head to tail */
    PROC operator [] ( isize arg ) -> monad<t_node*>
    {
        static i64 bad_accesses = 0;
        monad<t_node*> result;
        t_node* x_node = &nodes[ head_ ];
        if ( head_ == linked_list_sentinel || arg > list_size)
        {   ++bad_accesses;
            return { .value = nullptr, .error = true };
        }

        for (isize i=0; i < arg; ++i)
        {
            ERROR_GUARD( x_node->next >= 0, "Broken link is indicative of a logic issue" );
            x_node = &nodes[ x_node->next ];
        }
        result.value = x_node;
        return result;
    }

    /** WARNING: Does not protect you from an empty list */
    PROC head() -> t_node*
    {   ERROR_GUARD( head_ != 0, "Your code is unprotected from empty lists" ) ;
        return &nodes[ head_ ];
    }

    /** WARNING: Does not protect you from an empty list */
    PROC tail() -> t_node*
    {   ERROR_GUARD( head_ != 0, "Your code is unprotected from empty lists" ) ;
        return &nodes[ tail_ ];
    }

    // TODO: Indexer is bugged, I cant' for the life of me figured out why, some kind off by one error
    // TODO: Broken after API change
    struct indexer
    {
        /** What index in the container the current value is */
        isize index = 0;
        isize iteration = 0;
        t_self* context;
        t_node* value = nullptr;
        isize range_min = 0;
        isize range_max = 0;
        bool do_iteration = false;

        /** Returns true if this iteration should be used */
        PROC forward() -> fresult
        {
            bool next_invalid = (value->next < 0);
            do_iteration = (index < range_max);
            if (do_iteration && next_invalid)
            {   TYON_ERROR( "Container must be broken if the current node is negative" );
                TYON_BREAK();
            }
            if (next_invalid == false)
            {   value = &context->nodes[ value->next ];
            }
            index += 1;
            iteration += 1;
            return do_iteration;
        }

        /** Returns true if this iteration should be used */
        PROC backward() -> fresult
        {
            bool prev_invalid = (value->prev < 0);
            do_iteration = (index > range_min);
            if (do_iteration && prev_invalid)
            {   TYON_ERROR( "Container must be broken if the prev node is negative" );
                TYON_BREAK();
            }
            if (do_iteration)
            {   value = &context->nodes[ value->prev ];
            }
            index -= 1;
            iteration += 1;
            return do_iteration;
        }

        PROC operator == ( indexer& rhs ) -> bool
        {   return this->value->value == rhs.value; }

    };

    /** Uses exact inclusive range

        returns an invalid iterator on invalid range */
    PROC indexer_ranged( isize min = 0, isize max = 0 ) -> indexer
    {
        indexer result;
        // Flag an error is max is outsize of 'list_size' or 'head' is nullptr
        // Uses inclusive max
        if (min < 0 || max < 0 || max > list_size || min > max || head_ == linked_list_sentinel)
        { return result; }

        result = indexer {
            .index = min,
            .context = this,
            .value = (*this)[min].copy_default({}),
            .range_min = min,
            .range_max = max,
            .do_iteration = true
        };
        return result;
    }

    /** index the full range of the container from head to tail

        returns an invalid iterator on invalid range */
    PROC indexer_full() -> indexer
    {
        return indexer_ranged( 0, list_size -1 );
    }

};

template <typename T>
struct dynamic_span
{
    T* data;
    i64 size;
};

struct string
{
    using t_self = string;
    using t_char = char;

    i64 size_ = 0;
    array< dynamic_span<t_char> > parts;

    // TODO: We will have to do hashing for each individual at some point (performance optimization).
    // minihash hash;

    COPY_CONSTRUCTOR string() = default;
    COPY_CONSTRUCTOR string( const t_self& arg );
    COPY_CONSTRUCTOR string( fstring& arg );
    /** Measures the size of a cstring and creates a sized string minus the null terminator
     The string is null terminated by it is not included in the size. */
    COPY_CONSTRUCTOR string( cstring arg );

    inline
    PROC size() const -> i64
    {   return size_; }

    /** Should really be count but whatever */
    inline
    PROC parts_size() const -> i64
    { return parts.head_size; }

    PROC append( fstring arg ) -> string&;
    PROC operator += ( fstring rhs ) -> string&;
    operator fstring();

    // SECTION: Immutable functions
    PROC split_whitespace() const -> string;
    PROC join_parts( fstring_view connector ) const -> string;

};

template <typename T>
struct ntree_node
{
    // uid id;
    ntree_node* parent;
    array< ntree_node<T>*> children;
    T value;

};

template <typename T>
struct n_tree
{
    using node = ntree_node<T>;
    node* data;
    isize size;
    // The absolute parent of all, might be imaginary
    node* root_node;
    // Where this particular tree starts from, doesn't change anything, just convenience
    node* start_node;
    i32 max_depth;
    i32 max_breadth;

    DESTRUCTOR ~n_tree()
    {
        for (i32 i=0; i < this->size; ++i)
        {
            // this->data[i].children.deallocate();
        }
    }
};

template <typename t_key, typename t_value>
PROC std_unordered_map_key_exists( const std::unordered_map<t_key, t_value>& context, t_key key ) -> fresult
{   return context.find( key ) != context.end(); }


    enum class e_primitive : u8
    {
        none       = 0,
        any        = 1,
        integer_   = 2,
        float_     = 3,
        boolean_   = 4,
        character_ = 5,
        byte_      = 6,
        pointer_   = 7,
        string_    = 8,
        tyon_string = 9,
    };

    PROC string_cast( e_primitive arg ) -> fstring;

    struct dynamic_primitive
    {   union
        {   i64 integer_;
            f64 float_;
            bool boolean_;
            char character_;
            byte byte_;
            raw_pointer pointer_;
            fstring string_;
            string tyon_string;
            u8 _buffer[32];
        };
        e_primitive type;

        PROC get_integer() -> monad<i64>;

        PROC get_float() -> monad<f64>;

        PROC get_boolean() -> monad<bool>;

        PROC get_character() -> monad<char>;

        PROC get_byte() -> monad<byte>;

        PROC get_pointer() -> monad<raw_pointer>;

        PROC get_tyon_string() -> monad<string>;

        PROC get_string() -> monad<fstring>;

        CONSTRUCTOR dynamic_primitive();

        CONSTRUCTOR dynamic_primitive( const dynamic_primitive& arg );

        PROC operator= ( const dynamic_primitive& rhs ) -> dynamic_primitive&;

        PROC operator= ( const fstring& rhs ) -> dynamic_primitive&;

        PROC operator= ( int rhs ) -> dynamic_primitive&;
        PROC operator= ( i64 rhs ) -> dynamic_primitive&;
        PROC operator= ( f64 rhs ) -> dynamic_primitive&;
        PROC operator= ( bool rhs ) -> dynamic_primitive&;
        PROC operator= ( char rhs ) -> dynamic_primitive&;
        PROC operator= ( byte rhs ) -> dynamic_primitive&;

        /** Internal deduplication helper */
        PROC copy_from( const dynamic_primitive& rhs ) -> dynamic_primitive&;

        /** Internal container reset */
        PROC clean_old() -> void;

        DESTRUCTOR ~dynamic_primitive();

    };

    /** Per-type operations: each specialization carries the tag,
     * field access, and copy/destroy/parse ops for one stored
     * type, so type-agnostic code dispatches once instead of
     * switching. Formatting is not here: consumers format the
     * field directly (fmt::formatter<T> / format_as apply). */
    template <typename T> struct dynamic_traits;

    template <>
    struct dynamic_traits<i64>
    {
        static constexpr e_primitive tag = e_primitive::integer_;

        static PROC field( dynamic_primitive& self ) -> i64&
        {   return self.integer_; }

        static PROC field( const dynamic_primitive& self ) -> const i64&
        {   return self.integer_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.integer_ = src.integer_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {
            try { self.integer_ = std::stoll( arg ); return true; }
            catch (...) { return false; }
        }
    };

    template <>
    struct dynamic_traits<f64>
    {
        static constexpr e_primitive tag = e_primitive::float_;

        static PROC field( dynamic_primitive& self ) -> f64&
        {   return self.float_; }

        static PROC field( const dynamic_primitive& self ) -> const f64&
        {   return self.float_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.float_ = src.float_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {
            try { self.float_ = std::stod( arg ); return true; }
            catch (...) { return false; }
        }
    };

    template <>
    struct dynamic_traits<bool>
    {
        static constexpr e_primitive tag = e_primitive::boolean_;

        static PROC field( dynamic_primitive& self ) -> bool&
        {   return self.boolean_; }

        static PROC field( const dynamic_primitive& self ) -> const bool&
        {   return self.boolean_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.boolean_ = src.boolean_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {
            try {
                self.boolean_ = static_cast<bool>( std::stoll( arg ) );
                return true;
            }
            catch (...) { return false; }
        }
    };

    template <>
    struct dynamic_traits<char>
    {
        static constexpr e_primitive tag = e_primitive::character_;

        static PROC field( dynamic_primitive& self ) -> char&
        {   return self.character_; }

        static PROC field( const dynamic_primitive& self ) -> const char&
        {   return self.character_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.character_ = src.character_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {
            if (arg.empty()) { return false; }
            self.character_ = arg[0];
            return true;
        }
    };

    template <>
    struct dynamic_traits<byte>
    {
        static constexpr e_primitive tag = e_primitive::byte_;

        static PROC field( dynamic_primitive& self ) -> byte&
        {   return self.byte_; }

        static PROC field( const dynamic_primitive& self ) -> const byte&
        {   return self.byte_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.byte_ = src.byte_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {
            try {
                self.byte_ = static_cast<byte>( std::stoll( arg ) );
                return true;
            }
            catch (...) { return false; }
        }
    };

    template <>
    struct dynamic_traits<raw_pointer>
    {
        static constexpr e_primitive tag = e_primitive::pointer_;

        static PROC field( dynamic_primitive& self ) -> raw_pointer&
        {   return self.pointer_; }

        static PROC field( const dynamic_primitive& self ) -> const raw_pointer&
        {   return self.pointer_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   dst.pointer_ = src.pointer_; }

        static PROC destroy( dynamic_primitive& ) -> void {}

        static PROC parse( dynamic_primitive&, const fstring& ) -> bool
        {   return false; }
    };

    template <>
    struct dynamic_traits<fstring>
    {
        static constexpr e_primitive tag = e_primitive::string_;

        static PROC field( dynamic_primitive& self ) -> fstring&
        {   return self.string_; }

        static PROC field( const dynamic_primitive& self ) -> const fstring&
        {   return self.string_; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   new(&dst.string_) fstring{ src.string_ }; }

        static PROC destroy( dynamic_primitive& self ) -> void
        {   self.string_ = ""; }

        static PROC parse( dynamic_primitive& self, const fstring& arg ) -> bool
        {   self = arg; return true; }
    };

    template <>
    struct dynamic_traits<string>
    {
        static constexpr e_primitive tag = e_primitive::tyon_string;

        static PROC field( dynamic_primitive& self ) -> string&
        {   return self.tyon_string; }

        static PROC field( const dynamic_primitive& self ) -> const string&
        {   return self.tyon_string; }

        static PROC copy( dynamic_primitive& dst,
            const dynamic_primitive& src ) -> void
        {   new(&dst.tyon_string) string{ src.tyon_string }; }

        static PROC destroy( dynamic_primitive& self ) -> void
        {   self.tyon_string = string{}; }

        static PROC parse( dynamic_primitive&, const fstring& ) -> bool
        {   return false; }
    };

    /** Returns default constructed 'none' type on error */
    PROC dynamic_primitive_from_string( e_primitive input_type, fstring arg ) -> dynamic_primitive;
    PROC to_string( dynamic_primitive arg ) -> fstring;

    /** Checked typed extraction: returns the field only when the
     * stored tag matches T's trait tag; otherwise an error monad.
     * (Plain get_* stay for debuggability; this is the generic
     * equivalent with the tag check done once, correctly.) */
    template <typename T>
    PROC dynamic_get( const dynamic_primitive& self ) -> monad<T>
    {
        monad<T> result;
        bool tag_match = (self.type == dynamic_traits<T>::tag);
        if (tag_match == false) { result.error = true; return result; }
        result.value = dynamic_traits<T>::field( self );
        return result;
    }

    // Runtime dispatch on the stored tag. Callee contract:
    //   template <typename T> void invoke( dynamic_primitive& )
    // as a member of a wrapper struct. Visit instantiates
    // invoke<T> for the stored tag's T. A bare function
    // template name cannot be passed (no deduction), hence
    // the wrapper. Returns false for none/any/unknown tags.
    // Wrapping a plain function: give it invoke() directly
    // (forward to your existing function if you have one):
    //   struct print_wrapper {
    //       template <typename T>
    //       void invoke( dynamic_primitive& v ) const {
    //           fmt::println("{}", dynamic_traits<T>::field(v));
    //       }
    //   };
    //   bool handled = dynamic_visit(value, print_wrapper{});
    template <typename t_fn>
    PROC dynamic_visit( dynamic_primitive& self, t_fn&& fn ) -> fresult
    {
        switch (self.type)
        {
            case e_primitive::integer_:    fn.template invoke<i64>( self ); return true;
            case e_primitive::float_:      fn.template invoke<f64>( self ); return true;
            case e_primitive::boolean_:    fn.template invoke<bool>( self ); return true;
            case e_primitive::character_:  fn.template invoke<char>( self ); return true;
            case e_primitive::byte_:       fn.template invoke<byte>( self ); return true;
            case e_primitive::pointer_:    fn.template invoke<raw_pointer>( self ); return true;
            case e_primitive::string_:     fn.template invoke<fstring>( self ); return true;
            case e_primitive::tyon_string: fn.template invoke<string>( self ); return true;
            default: return false;
        }
    }

    /** Copy and swap helper */
    void swap( dynamic_primitive& a, dynamic_primitive& b );


}
