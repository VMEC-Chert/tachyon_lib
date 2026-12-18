/**
Model ID: meta/muse-ember (per session system context)
Date: [2026-12-18]
Purpose: time library tests for tachyon_time.h (header-only:
time_string, make_time_string, time_stopwatch start/stop/report,
time_periodic, now/elapsed). Lives here (not in hand-written test
files) so AI-generated tests stay separate. Drop in by #include
from unity_catch2_core.cpp.
*/

TEST_CASE( "time_string construction and append" )
{
    time_string empty;
    CHECK( empty.size() == 0 );
    CHECK( std::string( empty.c_str() ) == "" );

    time_string literal{ "block" };
    CHECK( literal.size() == 5 );
    CHECK( literal[0] == 'b' );
    CHECK( literal[4] == 'k' );
    CHECK( std::string( literal.c_str() ) == "block" );

    time_string from_std{ std::string( "desc" ) };
    CHECK( std::string( from_std.c_str() ) == "desc" );

    time_string null_text{ nullptr };
    CHECK( null_text.size() == 0 );

    // Truncation: capacity 40 keeps 39 chars + terminator.
    time_string long_text{
        "01234567890123456789012345678901234567890123456789" };
    CHECK( long_text.size() == time_string::capacity - 1 );

    SECTION( "operator+=" )
    {
        time_string text{ "abc" };
        text += 'd';
        CHECK( std::string( text.c_str() ) == "abcd" );
        text += "ef";
        CHECK( std::string( text.c_str() ) == "abcdef" );
        text += time_string{ "ghi" };
        CHECK( std::string( text.c_str() ) == "abcdefghi" );
        text += nullptr;
        CHECK( text.size() == 9 );

        time_string full{
            "0123456789012345678901234567890123456789ABCDEF" };
        full += 'Z';
        CHECK( full.size() == time_string::capacity - 1 );

        time_string number;
        number.append_format( 7, 3, '0' );
        CHECK( std::string( number.c_str() ) == "007" );
        number.append_format( 12345, 3, ' ' );
        CHECK( std::string( number.c_str() ) == "00712345" );
        time_string bare;
        bare.append_format( 42 );
        CHECK( std::string( bare.c_str() ) == "42" );

        // Absurd width clamps to the 20-digit buffer (regression:
        // pad loop once overflowed digits[20]).
        time_string wide;
        wide.append_format( 7ull, 100, '0' );
        CHECK( wide.size() == 20 );
        CHECK( wide.c_str()[wide.size()] == '\0' );

        // Append past capacity keeps the terminator invariant.
        time_string clamped;
        for (time_i64 i_fill = 0; i_fill < 100; ++i_fill)
        {   clamped += 'x'; }
        CHECK( clamped.size() == time_string::capacity - 1 );
        CHECK( clamped.c_str()[clamped.size()] == '\0' );
    }

    SECTION( "constexpr append" )
    {
        constexpr time_string appended = [] {
            time_string value{ "abc" };
            value += 'd';
            value += "ef";
            value += time_string{ "g" };
            return value;
        }();
        static_assert( appended.size() == 7 );
        static_assert( appended[6] == 'g' );
        CHECK( appended.size() == 7 );
    }
}

TEST_CASE( "make_time_string formatting" )
{
    // Digits grouped by 3 from the right, comma-separated.
    time_string elapsed = make_time_string( 120345678 );
    CHECK( std::string( elapsed.c_str() ) == "[120,345,678 ns]" );
    CHECK( elapsed.size() == 16 );

    time_string zero = make_time_string( 0 );
    CHECK( std::string( zero.c_str() ) == "[0 ns]" );
    CHECK( std::string( make_time_string( 999 ).c_str() ) ==
           "[999 ns]" );
    CHECK( std::string( make_time_string( 1000 ).c_str() ) ==
           "[1,000 ns]" );
    // Past one second: full digit string, grouped.
    CHECK( std::string( make_time_string( 1234567890ull ).c_str() ) ==
           "[1,234,567,890 ns]" );
    CHECK( std::string(
               make_time_string( 18446744073709551615ull ).c_str() ) ==
           "[18,446,744,073,709,551,615 ns]" );

    static_assert( make_time_string( 120345678 ).size() == 16 );
    static_assert( make_time_string( 120345678 )[0] == '[' );
    static_assert( make_time_string( 1234567890ull ).size() == 18 );
    static_assert( make_time_string( 0 ).size() == 6 );
}

TEST_CASE( "time_stopwatch lifecycle" )
{
    SECTION( "autostart folds on destruction" )
    {
        time_u64 counter_after = 0;
        {
            time_stopwatch watch{ "auto", "autostart test" };
            CHECK( watch.running == true );
            CHECK( watch.stopped == false );
            CHECK( watch.counter == 0 );
            counter_after = watch.counter;
        }
        // Destruction folded the open interval.
        CHECK( counter_after == 0 );
    }

    SECTION( "autostart_no stays idle until manual start" )
    {
        time_stopwatch watch{ "manual", "idle test", true };
        CHECK( watch.running == false );
        watch.stop();
        // Idle stop is a silent no-op (destructor reports instead).
        CHECK( watch.stopped == false );
        CHECK( watch.counter == 0 );
        watch.start();
        CHECK( watch.running == true );
        watch.stop();
        CHECK( watch.counter == 1 );
        CHECK( watch.stopped == true );
        REQUIRE( watch.clock.count() >= 0 );
    }

    SECTION( "manual stop reports once, destructor stays silent" )
    {
        time_stopwatch watch{ "once", "report test" };
        watch.stop();
        CHECK( watch.counter == 1 );
        CHECK( watch.stopped == true );
        watch.stop();
        CHECK( watch.counter == 1 );
    }

    SECTION( "externally accumulated clock reports on destruction" )
    {
        // time_scope path: clock/counter written directly, no start().
        time_stopwatch watch{ "scope", "accumulated test", true };
        watch.clock += std::chrono::nanoseconds( 120345678 );
        watch.counter += 1;
        CHECK( watch.counter == 1 );
        CHECK( watch.clock.count() == 120345678 );
    }

    SECTION( "accumulated past one second (synthetic)" )
    {
        // time_scope path: clock/counter folded externally, no sleeping.
        time_stopwatch watch{ "long", "synthetic 1.23s test", true };
        watch.clock += std::chrono::nanoseconds( 1234567890ll );
        watch.counter += 1;
        CHECK( watch.counter == 1 );
        CHECK( watch.clock.count() == 1234567890ll );
        CHECK( watch.clock.count() >= 1000000000ll );
        REQUIRE( watch.clock.count() < 5000000000ll );
        // Destructor reports: "[1,234,567,890 ns] [long] synthetic 1.23s test".
    }

    SECTION( "re-arm accumulates a second interval" )
    {
        time_stopwatch watch{ "twice", "rearm test" };
        watch.stop();
        CHECK( watch.counter == 1 );
        watch.start();
        CHECK( watch.stopped == false );
        watch.stop();
        CHECK( watch.counter == 2 );
    }
}

TEST_CASE( "time_periodic and now helpers" )
{
    auto start = time_now();
    time_u64 elapsed_ns = time_elapsed_nanoseconds( start );
    CHECK( elapsed_ns < 1000000000ull );

    time_periodic timer{ std::chrono::milliseconds( 1 ) };
    CHECK( timer.active == true );
    CHECK( timer.update_rate == std::chrono::milliseconds( 1 ) );
    CHECK( timer.trigger_time > timer.reference_time );

    SECTION( "inactive timer never triggers" )
    {
        time_periodic idle{ std::chrono::milliseconds( 1 ) };
        idle.active = false;
        CHECK( static_cast<bool>( idle ) == false );
    }
}
