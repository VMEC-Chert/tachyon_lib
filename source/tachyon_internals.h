
#pragma once

namespace tyon
{
// Default allocator for logger
template <typename T, usize align = 0>
struct log_allocator
{
    using value_type = char;
    using pointer_type = char*;
    using size_type = usize;
    using difference_type = std::ptrdiff_t;
    // using propagate_on_container_move_assignment = std::false_type;
    // using is_always_equal = std::true_type;
    // using rebind = void;

    template <typename t_allocator>
    struct rebind
    { using other = log_allocator<t_allocator, align>; };

    CONSTRUCTOR log_allocator() = default;

    PROC allocate( usize bytes, const void* hint = 0 )  -> T*
    {
        return memory_allocate_raw( bytes );
    }

    PROC deallocate( T* address, usize bytes )
    {
        return;
    }

};
template<typename A, typename B>
bool operator== ( log_allocator<A>& lhs, log_allocator<B>& rhs)
{ return true; }

template<typename A, typename B>
bool operator!= ( log_allocator<A>& lhs, log_allocator<B>& rhs)
{ return false; }

struct log_entry
{
    // using log_string = std::basic_string< char, std::char_traits<char>, log_allocator<char, 0> >;
    using log_string = fstring;

    e_log_entry type;
    log_string category;
    log_string message;
    time_date timestamp;
    source_location call_point;
};

FORWARD template <class> struct array;
// FORWARD template <class T = typename tyon::log_entry> struct array;
struct logger
{
    i32 flushed_messages = 0;
    tyon::string messages;
    array<log_entry> entries;
    bool console_output_enabled = true;
    bool string_output_enabled = true;
    i64 repeat_message_count = 0;
    i64 stdout_error_count = 0;
    i64 file_write_error_count = 0;

    std::mutex write_lock;
    fstring log_filename = "latest.log";
    FILE* log_file = nullptr;

    PROC write_message(
        fstring category,
        fstring message,
        e_log_entry type,
        tyon::source_location call_point
    ) -> void;
};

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

    /** Per-type operations (fmt formatter analogue): each descriptor
     * carries tag + raw access + copy/destroy/format/parse, so
     * type-agnostic consumers dispatch once instead of switching. */
    template <typename T> struct dynamic_traits;
    template <> struct dynamic_traits<i64> {
        static constexpr e_primitive tag = e_primitive::integer_;
        static i64& field( dynamic_primitive& self ) { return self.integer_; }
        static const i64& field( const dynamic_primitive& self ) { return self.integer_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.integer_ = src.integer_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { try { self.integer_ = std::stoll( arg ); return true; } catch (...) { return false; } }
    };
    template <> struct dynamic_traits<f64> {
        static constexpr e_primitive tag = e_primitive::float_;
        static f64& field( dynamic_primitive& self ) { return self.float_; }
        static const f64& field( const dynamic_primitive& self ) { return self.float_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.float_ = src.float_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { try { self.float_ = std::stod( arg ); return true; } catch (...) { return false; } }
    };
    template <> struct dynamic_traits<bool> {
        static constexpr e_primitive tag = e_primitive::boolean_;
        static bool& field( dynamic_primitive& self ) { return self.boolean_; }
        static const bool& field( const dynamic_primitive& self ) { return self.boolean_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.boolean_ = src.boolean_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { try { self.boolean_ = static_cast<bool>( std::stoll( arg ) ); return true; } catch (...) { return false; } }
    };
    template <> struct dynamic_traits<char> {
        static constexpr e_primitive tag = e_primitive::character_;
        static char& field( dynamic_primitive& self ) { return self.character_; }
        static const char& field( const dynamic_primitive& self ) { return self.character_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.character_ = src.character_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { if (arg.empty()) { return false; } self.character_ = arg[0]; return true; }
    };
    template <> struct dynamic_traits<byte> {
        static constexpr e_primitive tag = e_primitive::byte_;
        static byte& field( dynamic_primitive& self ) { return self.byte_; }
        static const byte& field( const dynamic_primitive& self ) { return self.byte_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.byte_ = src.byte_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { try { self.byte_ = static_cast<byte>( std::stoll( arg ) ); return true; } catch (...) { return false; } }
    };
    template <> struct dynamic_traits<raw_pointer> {
        static constexpr e_primitive tag = e_primitive::pointer_;
        static raw_pointer& field( dynamic_primitive& self ) { return self.pointer_; }
        static const raw_pointer& field( const dynamic_primitive& self ) { return self.pointer_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { dst.pointer_ = src.pointer_; }
        static void destroy( dynamic_primitive& ) {}
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", static_cast<const void*>( field( self ).data ) ); }
        static bool parse( dynamic_primitive&, const fstring& ) { return false; }
    };
    template <> struct dynamic_traits<fstring> {
        static constexpr e_primitive tag = e_primitive::string_;
        static fstring& field( dynamic_primitive& self ) { return self.string_; }
        static const fstring& field( const dynamic_primitive& self ) { return self.string_; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { new(&dst.string_) fstring{ src.string_ }; }
        static void destroy( dynamic_primitive& self ) { self.string_ = ""; }
        static fstring format( const dynamic_primitive& self ) { return fmt::format( "{}", field( self ) ); }
        static bool parse( dynamic_primitive& self, const fstring& arg ) { self = arg; return true; }
    };
    template <> struct dynamic_traits<string> {
        static constexpr e_primitive tag = e_primitive::tyon_string;
        static string& field( dynamic_primitive& self ) { return self.tyon_string; }
        static const string& field( const dynamic_primitive& self ) { return self.tyon_string; }
        static void copy( dynamic_primitive& dst, const dynamic_primitive& src ) { new(&dst.tyon_string) string{ src.tyon_string }; }
        static void destroy( dynamic_primitive& self ) { self.tyon_string = string{}; }
        static fstring format( const dynamic_primitive& self ) { string copy = field( self ); return fmt::format( "{}", static_cast<fstring>( copy ) ); }
        static bool parse( dynamic_primitive&, const fstring& ) { return false; }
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

    /** Type-agnostic dispatch: calls `fn` with the concrete
     * field reference for the stored type. `none`/`any` never
     * call `fn`. This is the one place consumers switch. */
    template <typename t_fn>
    void dynamic_visit( dynamic_primitive& self, t_fn&& fn )
    {
        switch (self.type)
        {
            case e_primitive::integer_:    fn( dynamic_traits<i64>::field( self ) ); break;
            case e_primitive::float_:      fn( dynamic_traits<f64>::field( self ) ); break;
            case e_primitive::boolean_:    fn( dynamic_traits<bool>::field( self ) ); break;
            case e_primitive::character_:  fn( dynamic_traits<char>::field( self ) ); break;
            case e_primitive::byte_:       fn( dynamic_traits<byte>::field( self ) ); break;
            case e_primitive::pointer_:    fn( dynamic_traits<raw_pointer>::field( self ) ); break;
            case e_primitive::string_:     fn( dynamic_traits<fstring>::field( self ) ); break;
            case e_primitive::tyon_string: fn( dynamic_traits<string>::field( self ) ); break;
            default: break;
        }
    }

    /** Copy and swap helper */
    void swap( dynamic_primitive& a, dynamic_primitive& b );

    struct cmdline_argument
    {
        fstring original;
        fstring original_value;
        fstring name;
        dynamic_primitive value;
        bool requires_value = false;
        bool is_value = false;
    };

    PROC string_to_i64( fstring arg ) -> monad<i64>;
    PROC string_to_f64( fstring arg ) -> monad<f64>;
    PROC string_cmdline_parse( fstring arg ) -> cmdline_argument;

    // Needs to be the very last thing because it contains everything
    struct library_context
    {
        bool initialized = false;
        /** I swear to god I have to create an operating system just to kill the
            ginormous penalty of asking for a large amount of memory nicely */
        i_allocator* global_allocator = nullptr;
        std::mutex global_allocator_lock;
        // Temporary. Needs to be removed when we have a proper global allocator
        std::mutex taint_allocator_lock;
        logger default_logger;
        raw_pointer null_read;
        raw_pointer null_write;
        array<cmdline_argument> cmdline_arguments;
        entity_list<file> files;
    };

    void
    library_context_init( library_context* arg );

    PROC library_process_cmdline_args( int argc, char** argv ) -> void;

}
