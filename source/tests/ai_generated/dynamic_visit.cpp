/**
Model ID: meta/muse-ember (per session system context)
Date: [2026-12-18]
Purpose: dynamic_primitive dispatch tests for tachyon_internals.h:
dynamic_visit (runtime tag dispatch to a generic callable),
dynamic_get<T> checked extraction, and
runtime-tag dispatch (type arrives as data, e_primitive tag).
Lives here (not in hand-written test files) so AI-generated tests
stay separate. Drop in by #include from unity_catch2_core.cpp.

Note: examples use plain named functions / function pointers,
not lambdas (clearer than generic-lambda visit examples).
*/

struct dynamic_visit_test_state
{
    static inline i64 seen_int = -1;
    static inline f64 seen_float = 0.0;
    static inline fstring seen_string;

    static void on_int( i64& field ) { dynamic_visit_test_state::seen_int = field; }
    static void on_float( f64& field ) { dynamic_visit_test_state::seen_float = field; }
    static void on_string( fstring& field ) { dynamic_visit_test_state::seen_string = field; }
};

/* Templated-form handler as a named generic functor (no lambda):
 * instantiated concretely per stored type by dynamic_visit. */
struct dynamic_visit_recorder
{
    template <typename T>
    void invoke( dynamic_primitive& value ) const
    {
        if constexpr ( std::is_same_v<T, i64> )
        {   dynamic_visit_test_state::seen_int =
                dynamic_traits<T>::field( value ); }
        else if constexpr ( std::is_same_v<T, f64> )
        {   dynamic_visit_test_state::seen_float =
                dynamic_traits<T>::field( value ); }
        else if constexpr ( std::is_same_v<T, fstring> )
        {   dynamic_visit_test_state::seen_string =
                dynamic_traits<T>::field( value ); }
    }
};

struct dynamic_add_float
{
    template <typename T>
    void invoke( dynamic_primitive& value ) const
    {
        if constexpr ( std::is_same_v<T, f64> )
        {   dynamic_traits<T>::field( value ) += 2.5; }
    }
};

TEST_CASE( "dynamic_visit templated form" )
{

    SECTION( "dispatches to the concrete field type" )
    {
        dynamic_primitive value;
        value = 42;
        bool handled = dynamic_visit( value, dynamic_visit_recorder{} );
        CHECK( handled == true );
        CHECK( value.integer_ == 42 );
    }

    SECTION( "mutates through the field reference" )
    {
        dynamic_primitive value;
        value = 1.5;
        bool handled = dynamic_visit( value, dynamic_add_float{} );
        CHECK( handled == true );
        CHECK( value.float_ == 4.0 );
    }

    SECTION( "none and unknown tags report unhandled" )
    {
        dynamic_primitive value;
        bool handled = dynamic_visit( value, dynamic_visit_recorder{} );
        CHECK( handled == false );
    }

    SECTION( "string field visits as fstring" )
    {
        dynamic_primitive value;
        value = fstring{ "hello" };
        dynamic_visit_test_state::seen_string = "";
        bool handled = dynamic_visit( value, dynamic_visit_recorder{} );
        CHECK( handled == true );
        CHECK( dynamic_visit_test_state::seen_string == "hello" );
    }
}

TEST_CASE( "dynamic_get checked extraction" )
{
    dynamic_primitive value;
    value = 42;

    auto as_int = dynamic_get<i64>( value );
    CHECK( as_int.error == false );
    CHECK( as_int.value == 42 );

    SECTION( "wrong type errors instead of reinterpreting" )
    {
        auto as_float = dynamic_get<f64>( value );
        CHECK( as_float.error == true );
        auto as_text = dynamic_get<fstring>( value );
        CHECK( as_text.error == true );
    }

    SECTION( "none errors for every type" )
    {
        dynamic_primitive empty;
        CHECK( dynamic_get<i64>( empty ).error == true );
        CHECK( dynamic_get<fstring>( empty ).error == true );
    }
}

TEST_CASE( "runtime-tag dispatch (type arrives as data)" )
{
    // The tag comes from data (e.g. a property's declared type or a
    // config token), never from a C++ type at the call site. Visit
    // selects the concrete field from the tag alone.
    struct Case { e_primitive tag; const char* text; };
    const Case cases[] = {
        { e_primitive::integer_, "42" },
        { e_primitive::float_, "1.5" },
        { e_primitive::boolean_, "1" },
        { e_primitive::character_, "z" },
        { e_primitive::byte_, "65" },
        { e_primitive::string_, "hello" },
    };
    for (const Case& entry : cases)
    {
        dynamic_primitive value =
            dynamic_primitive_from_string( entry.tag, entry.text );
        CHECK( value.type == entry.tag );

        dynamic_visit_test_state::seen_int = -1;
        bool handled = dynamic_visit( value, dynamic_visit_recorder{} );
        CHECK( handled == true );
        CHECK( to_string( value ).empty() == false );
    }

    SECTION( "unknown tag reports unhandled" )
    {
        dynamic_primitive value;
        value.type = static_cast<e_primitive>( 200 );
        CHECK( dynamic_visit( value, dynamic_visit_recorder{} ) == false );
    }
}
