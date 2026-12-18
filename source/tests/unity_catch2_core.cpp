// SECTION: Catch2 Includes
// Everything, but unity build
#if defined( TYON_REFLECTION_BAZEL_BUILD)
// Nothing yet
#else
#include "external/catch2/extras/catch_amalgamated.cpp"
#endif

//  Everything, but library mode
// #include "../../external/catch2/src/catch2/catch_all.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <catch2/catch_test_case_info.hpp>

// SECTION: Tachyon Library Includes
#include "../include_tachyon_lib_core.h"
// #include "../build_control/tachyon_lib_unity_core.cpp"

static tyon::library_context _library = {};

void test_init()
{
    // NOTE: No good working dir right now
    // tyon::file_set_working_directory( tyon::file_self_directory().string() + "/.." );
    // NOTE: Must make library context first because it holds global allocators
    // We can actually set up some defautl arguments here before calling init
    tyon::library_context_init( &_library );
    tyon::g_logger->console_output_enabled = true;
    // tyon::library_process_cmdline_args( argc, argv );
    TYON_LOG( "Finished initializing for catch2 test" );

}

class catch2_main_hook : public Catch::EventListenerBase {
public:
    using EventListenerBase::EventListenerBase;

    void testRunStarting(Catch::TestRunInfo const&) override {
        // Your global setup code here (e.g., Init Engine)
        test_init();
    }

    void testRunEnded(Catch::TestRunStats const&) override {
        // Your global teardown code here
    }
};
CATCH_REGISTER_LISTENER( catch2_main_hook );

/* SECTION: Test Definitions */
using namespace tyon;

/** Optional tests */
#include "ai_generated/entity_subsystem_order.cpp"
#include "ai_generated/time_stopwatch.cpp"
#include "ai_generated/dynamic_visit.cpp"
// #include "ai_generated/grok_containers_1.cpp"

TEST_CASE( "Memory Alignment Helpers", "memory" )
{

    SECTION( "memory_padding" )
    {
        // pointer version - unaligned
        CHECK( memory_padding( 4,  (void*)0xDEAD ) == 3 );
        CHECK( memory_padding( 16, (void*)0xF003 ) == 13 );
        CHECK( memory_padding( 2,  (void*)0x0ad3 ) == 1 );
        CHECK( memory_padding( 25, (void*)0x2afd ) == 20);
        CHECK( memory_padding( 4,  (void*)0x0021 ) == 3 );

        // pointer - already aligned
        CHECK( memory_padding( 4,  (void*)0x0020 ) == 0 );
        CHECK( memory_padding( 4,  (void*)0xDEA4 ) == 0 );
        // int pointer version
        CHECK( memory_padding( 4,  (int*)0xDEAD ) == 3  );
        CHECK( memory_padding( 16, (int*)0xF003 ) == 13 );
        CHECK( memory_padding( 2,  (int*)0x0ad3 ) == 1  );
        CHECK( memory_padding( 25, (int*)0x2afd ) == 20 );
        CHECK( memory_padding( 4,  (int*)0x0021 ) == 3  );

        // User defined type version
        CHECK( memory_padding( 4,  (uid*)0xDEAD ) == 3  );
        CHECK( memory_padding( 16, (uid*)0xF003 ) == 13 );
        CHECK( memory_padding( 2,  (uid*)0x0ad3 ) == 1  );
        CHECK( memory_padding( 25, (uid*)0x2afd ) == 20 );
        CHECK( memory_padding( 4,  (uid*)0x0021 ) == 3  );

        // Integer version
        CHECK( memory_padding( 4,    0xDEAD ) == 3    );
        CHECK( memory_padding( 16,   0xF003 ) == 13   );
        CHECK( memory_padding( 2,    0x0ad3 ) == 1    );
        CHECK( memory_padding( 25,   0x2afd ) == 20   );
        CHECK( memory_padding( 4,    0x0021 ) == 3    );
    }

    SECTION( "memory_align" )
    {

        CHECK( memory_align( 0xDEAD,  4 ) == 0xDEB0  );
        CHECK( memory_align( 0xF003, 16 ) == 0xF010  );
        CHECK( memory_align( 0x0ad3,  2 ) == 0x00ad4 );
        CHECK( memory_align( 0x2afd, 25 ) == 0x2b11  );
        CHECK( memory_align( 0x0021,  4 ) == 0x0024  );
        CHECK( memory_align( 0x0021,  64 ) == 0x0040 );

        CHECK( memory_align_typed<i32>( 1, 64) == 64 );
    }
}

TEST_CASE( "uid/uuid Unique Identifiers" )
{
    uid valid = uuid_generate();
    CHECK( valid.valid() );

    uid invalid;
    CHECK( invalid.valid() == false );

    uid copy1 = uuid_generate();
    copy1.id = 25;
    uid copy2 = copy1;
    CHECK( memcmp( &copy1, &copy2, sizeof( uid) ) == 0 );

    uid equal1 = uuid_generate();
    equal1.id = 25;
    uid equal2 = equal1;
    CHECK( equal1 == equal2 );

    uid equal_different1 = uuid_generate();
    equal_different1.id = 25;
    uid equal_different2 = uuid_generate();
    CHECK( (equal_different1 == equal_different2) == false );

    // Unimplimented
    // uid inequal1 = uuid_generate();
    // inequal1.id = 25;
    // uid inequal2 = inequal1;
    // CHECK( inequal1 != inequal2 );

}

TEST_CASE( "Compile Time Library" )
{
    // constexpr uid v1;
    // // uid c1 = compile_expression( v1 );

    // constexpr uid v2;
    // // uid c2 = compile_expression( v2 );
    // uid c3 = compile_expression( 9 + 10 );
    // constexpr uid v3 = 0;

    // constexpr int c4 = compile_expression( 9 + 10 );

}

TEST_CASE( "tyon::string" )
{
    cstring c_str = "hello world";
    fstring f_str = "hello world";
    string str_1 = c_str;
    string str_2 = f_str;
    // cstring copy
    CHECK( memory_same_raw( str_1.parts[0].data, c_str, sizeof(c_str)  ) );
    TYON_LOGF( "cstring to tyon::string result: {}", str_1.parts[0].data );
    // fstring copy
    CHECK( memory_same_raw( str_1.parts[0].data, f_str.data(), f_str.size()  ) );

    string str_4;
    str_4 += "The";
    str_4 += "quick";
    str_4 += "brown";
    // str_4.parts.resize( 3 );
    // str_4.parts[0].data = "The"; str_4.parts[0].size = fstring_view( "The" ).size();
    // str_4.parts[1].data = "quick"; str_4.parts[1].size = fstring_view( "quick" ).size();
    // str_4.parts[2].data = "brown"; str_4.parts[2].size = fstring_view( "brown" ).size();

    string str_5 = str_4.join_parts( " " );
    fstring_view the_quick = "The quick brown";
    CHECK( memory_same_raw( str_5.parts[0].data, the_quick.data(), the_quick.size() ));
    TYON_LOGF( "join_parts ' ' result: '{}'", str_5.parts[0].data );

    auto str_3 = str_2.split_whitespace();
    CHECK( (str_3.parts[0].size == 5 &&
            str_3.parts[1].size == 5) );
    TYON_LOGF( "split_whitespace(): '{}' '{}'", str_3.parts[0].data, str_3.parts[1].data );
    fflush( stdout );
}

TEST_CASE( "tyon::array" )
{
    SECTION( "change_allocation()" ) {
        array<int> arr_1;
        arr_1.change_allocation(10);
        CHECK( arr_1.size_ == 10 );
    }
    SECTION( "push_tail()" ) {
        array<int> arr_1;
        arr_1.push_tail( 1 );
        arr_1.push_tail( 2 );
        arr_1.push_tail( 3 );
        CHECK( arr_1[ 2 ] == 3 );
        CHECK( arr_1.data[2] == 3 );

        // Check element editing works okay
        arr_1[2] = 42;
        CHECK( arr_1.data[2] == 42 );
    }
    SECTION( "Initializer list constructor" ){
        int ref[5] = { 5, 42, 19, 12, 150 };
        array<int> arr_1 { 5, 42, 19, 12, 150 };
        CHECK( memory_same_raw( ref, arr_1.data, 5 ) );
    }
    SECTION ( "pop_tail()" ){
        array<int> arr_1 { 1, 50, 530, 43, 639 };
        auto pop_result = arr_1.pop_tail();
        CHECK( pop_result.error == false );
        CHECK( pop_result.value == 639 );
        CHECK (arr_1.size() == 4 );

        auto pop_result_2 = arr_1.pop_tail();
        CHECK( pop_result_2.copy_default( -1 ) == 43 );
        auto pop_result_3 = arr_1.pop_tail();
        CHECK( pop_result_3.copy_default( -1 ) == 530 );
    }

    SECTION( "linear_search()" ) {
        array<i32> arr = { 5, 15, 25, 35 };
        auto search = arr.linear_search( []( i32 arg ) { return arg == 25; } );
        CHECK( search.match_found );
        CHECK( search.index == 2 );
        CHECK( *search.match == 25 );
    }

    SECTION( "linear_search_value()" ) {
        array<i32> arr = { 5, 15, 25, 35 };
        auto search = arr.linear_search_value( 25 );
        CHECK( search.match_found );
        CHECK( search.index == 2 );
        CHECK( *search.match == 25 );
    }
    SECTION ( "copy assignment operator =" ) {
        array<i32> arr = { 1, 2, 3 };
        array<i32> other;
        other = arr;
        CHECK( other.size() == arr.size() );
        CHECK( other[0] == 1 );
        CHECK( other[2] == 3);
    }
}

TEST_CASE( "tyon::linked_list" )
{
    SECTION( "remove_node" )
    {
        linked_list<i32> list;
        list.resize(8);

        auto* n1 = list.push_tail(1);
        auto* n2 = list.push_tail(2);
        auto* n3 = list.push_tail(3);
        auto* n4 = list.push_tail(4);

        CHECK(list.size() == 4);
        list.remove_node(n2);
        CHECK(list.size() == 3);
        CHECK(list[0].value->value == 1);
        CHECK(list[1].value->value == 3);
        CHECK(list[2].value->value == 4);
        CHECK(n1->next == n3->index);
        CHECK(n3->prev == n1 ->index);

        list.remove_node(n1);
        CHECK(list.size() == 2);
        CHECK(list.head()->value == 3);
        CHECK(list.head()->prev == linked_list_sentinel);

        list.remove_node(n4);
        CHECK(list.size() == 1);
        CHECK(list.tail()->value == 3);
        CHECK(list.tail()->next == linked_list_sentinel);

        list.remove_node( n3 );
        CHECK( list.size() == 0 );
        CHECK( list.tail_ == 0 );
        CHECK( list.head_ == 0);

        list.remove_node( n1 );
        CHECK( list.size() == 0 );
    }
}

TEST_CASE( "math" )
{
    i32 x1 = 25;
    i32 x2 = 100;
    CHECK( transfer_quantity( &x1, &x2, 25 ) );
    CHECK( x1 == 0 );
    CHECK( x2 == 125 );

     i32 y1 = 57;
     i32 y2 = 20;
    CHECK( transfer_quantity_all( &y1, &y2 ) );
    CHECK( y1 == 0 );
    CHECK( y2 == 77 );
}
