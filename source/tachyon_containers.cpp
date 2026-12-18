
#include "include_tachyon_lib_core.h"

namespace tyon
{

    COPY_CONSTRUCTOR string::string( const t_self& arg )
    {
        parts = {};
        size_ = arg.size_;
        i64 i_limit = arg.parts.head_size;
        parts.resize( i_limit );
        dynamic_span<char> x_part;
        dynamic_span<char>* x_new_part = nullptr;

        // Copy all parts across
        for (i64 i=0; i < i_limit; ++i)
        {
            x_new_part = this->parts.address(i);
            x_part = arg.parts[i];

            x_new_part->data = memory_allocate<t_char>( x_part.size );
            x_new_part->size = x_part.size;
            memory_copy<t_char>( x_new_part->data, x_part.data, x_part.size );
        }
    }

    COPY_CONSTRUCTOR string::string( fstring& arg )
    {
        parts = {};
        size_ = 0;
        parts.resize( 1 );

        dynamic_span<t_char>& new_part = parts[0];
        size_ = arg.size();
        new_part.size = size_;
        new_part.data = memory_allocate<t_char>( size_ + 4 );
        memory_copy<t_char>( new_part.data, arg.data(), arg.size() );
    }

    COPY_CONSTRUCTOR string::string( cstring arg )
    {
        parts = {};
        size_ = 0;
        parts.resize( 1 );

        i64 max_string_size = 1_GiB;
        i64 size = 0;
        // NOTE: Tried to use if (arg[size] == 0) { break; } in a normal for
        // loop but that lead to including the null terminator in the size
        bool null_terminator = false;
        for (;size < max_string_size; )
        {   null_terminator = (arg[size] == char(0));
            if (null_terminator) { break; }
            ++size;
        }

        dynamic_span<t_char>& new_part = parts[0];
        size_ = size;
        new_part.size = memory_align( size_, 4 );
        // Add extra null termination
        new_part.data = memory_allocate<t_char>( parts[0].size + 4 );
        memory_copy<t_char>( new_part.data, arg, size );
    }

    PROC string::append( fstring arg ) -> string&
    {
        dynamic_span<char> message;
        message.size = arg.size();
        message.data = memory_allocate<char>( message.size + 1);
        parts.push_tail( message );
        memory_copy_raw( message.data, arg.data(), message.size );
        size_ += message.size;

        return *this;
    }

    PROC string::operator += ( fstring rhs ) -> string&
    {
        this->append( rhs );
        return *this;
    }

    string::operator fstring()
    {
        PROFILE_SCOPE_FUNCTION();
        fstring result;
        result.reserve( size_ + 4 );
        dynamic_span<char> x_part;
        for (i64 i=0; i < parts.head_size; ++i)
        {
            x_part = parts[i];
            result.append( x_part.data, x_part.size );
        }
        return result;
    }

    PROC string::split_whitespace() const -> string
    {
        // It's more code to work on a multi-part string so we'll join it first.
        string result;
        string joined = this->join_parts( "" );;
        // Pre-allocate based on lower bound of average word size
        const i64 average_word_size = 4;
        result.parts.change_allocation( i64(ceil(f32(result.size_) / average_word_size )) );
        dynamic_span<char> str = joined.parts[0];

        /** State Varients
            first char non-space - in_whitespace 0 | i_part_start 0
            first char space - in_whitespace 0 | i_part_start 0
         */
        // SECTION: Loop state
        // Have we started recording the size of a part
        bool start_recorded = false;
        // Start index of a new string
        i64 i_part_start = 0;
        i64 i_limit = str.size;
        i32 x_char = 0;
        dynamic_span<char> new_part;
        for (i64 i=0; i < i_limit; ++i)
        {
            x_char = str.data[i];
            bool end_string = (std::isspace( x_char ) && start_recorded);
            bool start_string = (std::isspace( x_char ) == false && start_recorded == false);
            if (end_string)
            {
                // Create new string part
                // NOTE: I haven't figured out the right math in my head for size
                // calculation but this seems right
                new_part.size = (i - i_part_start);
                new_part.data = memory_allocate<t_char>( new_part.size + 4);
                memory_copy<t_char>( new_part.data, str.data + i_part_start, new_part.size );
                // Push string and Reset `part` and `start_recorded`
                result.size_ += new_part.size;
                result.parts.push_tail( new_part );
                new_part = {};
                start_recorded = false;
            }
            else if (start_string)
            {
                i_part_start = i;
                start_recorded = true;
            }
        }
        // SPECIAL CASE:
        // Must've reached the end with a recorded string, we can save it as a string part
        if (start_recorded)
        {
            // Create new string part
            new_part.size = (str.size - i_part_start);
            new_part.data = memory_allocate<t_char>( new_part.size + 4);
            memory_copy<t_char>( new_part.data, str.data + i_part_start, new_part.size );
            // Push string and Reset part
            result.size_ += new_part.size;
            result.parts.push_tail( new_part );
        }

        return result;
    }

    PROC string::join_parts( fstring_view connector ) const -> string
    {
        string result;

        i64 connector_size = connector.size();
        // Size of all parts + connector + some arbitrary SIMD padding / null termination
        i64 allocation = (size_ + (connector_size * parts_size()) + 12);
        t_char* storage = memory_allocate<t_char>( allocation );

        if (storage == nullptr) { return string{}; }

        result.parts.resize( 1 );
        result.size_ = allocation;
        // Collapse on 0 size if something went wrong
        result.parts[0] = { storage, 0 };

        i64 parts_limit = parts_size();
        i64 writehead = 0;
        dynamic_span<t_char> x_part;

        // Combine each part of the string
        for (i64 i = 0; i < parts_limit; ++i)
        {
            x_part = parts[i];
            // Don't add connecting string to beginning of first part
            if (connector_size && i != 0)
            {
                memory_copy<t_char>( (storage + writehead), (t_char*)connector.data(), connector_size );
                writehead += connector_size;
            }
            memory_copy<t_char>( (storage + writehead), x_part.data, x_part.size );
            writehead += x_part.size;
        }
        // Save calculated size to result string
        // NOTE: writehad is left on the next char to write on, not the current one, so it's a "size"
        // NOTE: I got this wrong and tried to -1 te writehead in a fit of rage, this is wrong.
        result.size_ = writehead;
        result.parts[0].size = result.size_;
        ERROR_GUARD( writehead < allocation - 1, "More chars were written than allocated" );
        return result;
    }

    PROC image_color_reorder_inplace_u8_bgra_rgba( image<rgba> arg ) -> image<bgra>
    {
        PROFILE_SCOPE_FUNCTION();
        using t_color_in = rgba;
        using t_color_out = bgra;
        static_assert( sizeof(t_color_in) == sizeof(t_color_in),
                       "Input and output color must bother have the same size and RGBA components" );
        static_assert( std::is_same_v<t_color_out, t_color_in> == false,
                       "Having the same input and output type both is likely a bug" );
        u32 temp_1 = 0;
        u32 temp_2 = 0;
        t_color_in* read = arg.data;
        t_color_out* write = raw_pointer( arg.data );
        i64 i_limit = arg.size_pixels();
        for (i64 i_pixel=0; i_pixel < i_limit; ++i_pixel)
        {
            /** Move RGB down 1 byte/8 bits and replace the A channel moving it up 3 bytes 24 bits
                RGBA    RRGGBB00    000000AA
                ARGB    00RRGGBB    AA000000
            */
            static_assert( REFLECTION_LITTLE_ENDIAN, "Size is fixed" );
            temp_1 = std::bit_cast<u32>( read[ i_pixel ]);
            temp_1 = (temp_1 >> 8) | ((temp_1 & 0xFF) << 24);
            write[ i_pixel ] = std::bit_cast<bgra>( temp_1 );
        };
        image<t_color_out> result;
        result.data = raw_pointer(arg.data);
        result.size = arg.size;
        return result;
    }


    PROC string_cast( e_primitive arg ) -> fstring
    {
        switch (arg)
        {
            case e_primitive::none:       return "e_primitive::none";
            case e_primitive::any:        return "e_primitive::any";
            case e_primitive::integer_:   return "e_primitive::integer_";
            case e_primitive::float_:     return "e_primitive::float_";
            case e_primitive::boolean_:   return "e_primitive::boolean_";
            case e_primitive::character_: return "e_primitive::character_";
            case e_primitive::byte_:      return "e_primitive::byte_";
            case e_primitive::pointer_:   return "e_primitive::pointer_";
            case e_primitive::string_:    return "e_primitive::string_";
            case e_primitive::tyon_string:    return "e_primitive::tyon_string";
        }
        return "no_conversion_found";
    }

    PROC dynamic_primitive::get_string() -> monad<fstring>
    {   monad<fstring> result;
        if (type == e_primitive::string_)
        {   result.value = string_;
        }
        else
        {   result.error = true;
        }
        return result;
    }

    PROC dynamic_primitive::get_integer() -> monad<i64>
    {
        if (type == e_primitive::integer_)
        {   return { integer_, false }; }
        return { 0, true };
    };

    PROC dynamic_primitive::get_float() -> monad<f64>
    {
        if (type == e_primitive::integer_)
        {   return { float_, false }; }
        return { 0.0, true };
    };

    PROC dynamic_primitive::get_boolean() -> monad<bool>
    {
        if (type == e_primitive::integer_)
        {   return { boolean_, false }; }
        return { false, true };
    };

    PROC dynamic_primitive::get_character() -> monad<char>
    {
        if (type == e_primitive::integer_)
        {   return { character_, false }; }
        return { 0, true };
    };

    PROC dynamic_primitive::get_byte() -> monad<byte>
    {
        if (type == e_primitive::byte_)
        {   return { byte_, false }; }
        return { byte{0}, true };
    };

    PROC dynamic_primitive::get_pointer() -> monad<raw_pointer>
    {
        if (type == e_primitive::byte_)
        {   return { pointer_, false }; }
        return { nullptr, true };
    };

    PROC dynamic_primitive::get_tyon_string() -> monad<string>
    {
        if (type == e_primitive::tyon_string)
        {   return { tyon_string, false }; }
        return { {}, true };
    };

    CONSTRUCTOR dynamic_primitive::dynamic_primitive()
    {   memory_zero_raw( this, sizeof(dynamic_primitive));
    }

    CONSTRUCTOR dynamic_primitive::dynamic_primitive( const dynamic_primitive& arg )
    {   memory_zero_raw( this, sizeof(dynamic_primitive));
        copy_from( arg );
    }

    PROC dynamic_primitive::operator= ( const dynamic_primitive& rhs ) -> dynamic_primitive&
    {   return copy_from( rhs );
    }

    PROC dynamic_primitive::operator= ( const fstring& rhs ) -> dynamic_primitive&
    {   clean_old();
        new(&string_) fstring { rhs };
        type = e_primitive::string_;
        return *this;
    }

    /* why: typed assignment implies the stored type, so property
     * consumers need one set path (assign) instead of per-type
     * setters. Scalars only; string via the fstring overload. */
    PROC dynamic_primitive::operator= ( int rhs ) -> dynamic_primitive&
    {   clean_old();
        integer_ = rhs;
        type = e_primitive::integer_;
        return *this;
    }

    PROC dynamic_primitive::operator= ( i64 rhs ) -> dynamic_primitive&
    {   clean_old();
        integer_ = rhs;
        type = e_primitive::integer_;
        return *this;
    }

    PROC dynamic_primitive::operator= ( f64 rhs ) -> dynamic_primitive&
    {   clean_old();
        float_ = rhs;
        type = e_primitive::float_;
        return *this;
    }

    PROC dynamic_primitive::operator= ( bool rhs ) -> dynamic_primitive&
    {   clean_old();
        boolean_ = rhs;
        type = e_primitive::boolean_;
        return *this;
    }

    PROC dynamic_primitive::operator= ( char rhs ) -> dynamic_primitive&
    {   clean_old();
        character_ = rhs;
        type = e_primitive::character_;
        return *this;
    }

    PROC dynamic_primitive::operator= ( byte rhs ) -> dynamic_primitive&
    {   clean_old();
        byte_ = rhs;
        type = e_primitive::byte_;
        return *this;
    }

    PROC dynamic_primitive::copy_from( const dynamic_primitive& rhs ) -> dynamic_primitive&
    {
        clean_old();
        switch (rhs.type)
        {
            case e_primitive::integer_:    dynamic_traits<i64>::copy( *this, rhs ); break;
            case e_primitive::float_:      dynamic_traits<f64>::copy( *this, rhs ); break;
            case e_primitive::boolean_:    dynamic_traits<bool>::copy( *this, rhs ); break;
            case e_primitive::character_:  dynamic_traits<char>::copy( *this, rhs ); break;
            case e_primitive::byte_:       dynamic_traits<byte>::copy( *this, rhs ); break;
            case e_primitive::pointer_:    dynamic_traits<raw_pointer>::copy( *this, rhs ); break;
            case e_primitive::string_:     dynamic_traits<fstring>::copy( *this, rhs ); break;
            case e_primitive::tyon_string: dynamic_traits<string>::copy( *this, rhs ); break;
            default: break;
        }
        type = rhs.type;
        return *this;
    }

    DESTRUCTOR dynamic_primitive::~dynamic_primitive()
    {
        clean_old();
    }

    PROC dynamic_primitive::clean_old() -> void
    {
        switch (type)
        {
            case e_primitive::string_:     dynamic_traits<fstring>::destroy( *this ); break;
            case e_primitive::tyon_string: dynamic_traits<string>::destroy( *this ); break;
            default: break;
        }
        memory_zero_raw( &this->_buffer, 32);
        type = e_primitive::none;
    }

    PROC dynamic_primitive_from_string( e_primitive input_type, fstring arg ) -> dynamic_primitive
    {
        dynamic_primitive result;
        bool ok = false;
        switch (input_type)
        {
            case e_primitive::integer_:    ok = dynamic_traits<i64>::parse( result, arg ); break;
            case e_primitive::float_:      ok = dynamic_traits<f64>::parse( result, arg ); break;
            case e_primitive::boolean_:    ok = dynamic_traits<bool>::parse( result, arg ); break;
            case e_primitive::character_:  ok = dynamic_traits<char>::parse( result, arg ); break;
            case e_primitive::byte_:       ok = dynamic_traits<byte>::parse( result, arg ); break;
            case e_primitive::string_:     ok = dynamic_traits<fstring>::parse( result, arg ); break;
            default: break;
        }
        if (ok) { result.type = input_type; }
        return result;
    }

    PROC to_string( dynamic_primitive arg ) -> fstring
    {
        switch (arg.type)
        {
            case e_primitive::none:        return "none";
            case e_primitive::any:         TYON_BREAK(); break;
            case e_primitive::integer_:    return fmt::format( "{}", arg.integer_ );
            case e_primitive::float_:      return fmt::format( "{}", arg.float_ );
            case e_primitive::boolean_:    return fmt::format( "{}", arg.boolean_ );
            case e_primitive::character_:  return fmt::format( "{}", arg.character_ );
            case e_primitive::byte_:       return fmt::format( "{}", arg.byte_ );
            case e_primitive::pointer_:    return fmt::format( "{}", static_cast<const void*>( arg.pointer_.data ) );
            case e_primitive::string_:     return fmt::format( "{}", arg.string_ );
            case e_primitive::tyon_string:
            {
                string copy = arg.tyon_string;
                return fmt::format( "{}", fstring( copy ) );
            }
        }
        return fstring{};
    }

    PROC log_error_result( fstring message, bool error ) -> void
    {
        if (error)
        {   TYON_ERRORF( "{} : Failed", message ); }
        else
        {   TYON_LOGF( "{} : Succeeded", message ); }
    }

}

}
