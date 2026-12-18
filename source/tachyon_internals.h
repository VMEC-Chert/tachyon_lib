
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
