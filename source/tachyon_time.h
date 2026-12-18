#pragma once

/* Time library: header-only. Clock aliases, now/elapsed helpers,
 * time_periodic, time_string, time_stopwatch. Self-contained
 * (<chrono>/<cstdint>/<cstdio>/<string> only; time_u64/time_i64
 * replace the code-helpers fixed-width aliases), usable pre-init.
 * Logging goes through the inline time_log_message sink below
 * (stdout); this header names no logger/fmt type and needs no
 * link dependency. Fat logging types (time_scope) stay in
 * tachyon_library.h. */

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

namespace tyon
{

    using time_u64 = std::uint64_t;
    using time_i64 = std::int64_t;
    using time_f32 = float;
    using time_f64 = double;

    namespace chrono = std::chrono;
    using namespace std::chrono_literals;

    // >>> Simple Types >>>

    /// Has no time period adjustments, is most accurate for time measurements
    using monotonic_time = chrono::time_point< chrono::steady_clock >;
    /// Calender time from system_clock
    using date_time = chrono::time_point< chrono::system_clock >;

    // Pointless, has very close to no consistent implementation
    // using time_utc = chrono::time_point< chrono::utc_clock >;
    /// Atomic Time
    // using time_tai = chrono::time_point< chrono::tai_clock >;
    // using time_gps = chrono::time_point< chrono::gps_clock >;

    /// Has no time period adjustments, is most accurate for time measurements
    using time_monotonic = chrono::time_point< chrono::steady_clock >;
    using time_monotonic_ns = time_u64;
    using time_monotonic_s = time_f64;
    /// Calender time from system_clock
    using time_date = chrono::time_point< chrono::system_clock >;
    using time_date_ns = time_u64;
    using time_duration = chrono::duration<time_u64, std::nano>;
    using time_duration_ns = time_u64;

    inline time_monotonic g_program_epoch = chrono::steady_clock::now();

    /* Time functions */

    /** Returns a high precision, clock update unaffected time point.

     This should usually be derived from the RDTSC or a similar high precision time soruce. */
    inline monotonic_time time_now()
    { return chrono::steady_clock::now(); }

    inline time_date time_now_utc()
    { return chrono::system_clock::now(); }

    inline time_u64 time_now_ns()
    {
        using t_duration = chrono::duration<time_u64, std::nano>;
        t_duration epoch = chrono::steady_clock::now().time_since_epoch();
        time_u64 result = chrono::duration_cast< t_duration >( epoch ).count();
        return result;
    }

    template <typename t_numeric = time_u64>
    t_numeric
    time_to_epoch_nanoseconds( time_date arg )
    {
        using namespace std::chrono;
        using t_duration = duration<t_numeric, std::nano >; (void)t_duration{};
        t_numeric result = time_point_cast<t_duration>( arg ).time_since_epoch().count();

        return result;
    }

        template <typename t_numeric = time_i64>
    t_numeric
    time_to_epoch_nanoseconds( time_monotonic arg )
    {
        using namespace std::chrono;
        using t_duration = duration<t_numeric, std::nano >; (void)t_duration{};
        t_numeric result = time_point_cast<time_monotonic, t_duration>( arg.time_since_epoch() );

        return result;
    }

    template <typename t_numeric = time_f32>
    t_numeric
    time_now_utc_seconds()
    {
        using t_duration = chrono::duration<t_numeric, std::ratio<1>>;  (void)t_duration{};
        time_date::duration epoch = chrono::system_clock::now().time_since_epoch();
        t_numeric result = chrono::duration_cast< t_duration >( epoch ).count();
        return result;
    }

    template <typename t_numeric>
    time_u64
    time_now_utc_nanoseconds()
    {
        using t_duration = chrono::duration<t_numeric, std::nano>;
        t_duration epoch = chrono::system_clock::now().time_since_epoch();
        t_numeric result = chrono::duration_cast< t_duration >( epoch ).count();
        return result;
    }

    /// Returns time since program start in a given numeric type
    template<typename t_numeric = time_f32>
    t_numeric
    time_elapsed_seconds()
    {
        using t_duration = chrono::duration<t_numeric, std::ratio<1>>;
        t_duration elapsed = time_now() - g_program_epoch;
        t_numeric elapsed_conversion = chrono::duration_cast< t_duration >( elapsed ).count();

        return elapsed_conversion;
    }

    /// Returns time since a given time point in a given numeric type
    template <typename t_numeric = time_f32>
    t_numeric
    time_elapsed_seconds( monotonic_time start )
    {
        using t_duration = chrono::duration<t_numeric, std::ratio<1>>;
        t_duration elapsed = time_now() - start;
        t_numeric elapsed_conversion = chrono::duration_cast< t_duration >( elapsed ).count();

        return elapsed_conversion;
    }

    /// Returns time since a given time point in a given numeric type
    template <typename t_numeric = time_u64>
    t_numeric
    time_elapsed_nanoseconds( time_monotonic start )
    {
        using t_duration = chrono::duration<t_numeric, std::nano>;
        t_duration elapsed = time_now() - start;
        t_numeric elapsed_conversion = chrono::duration_cast< t_duration >( elapsed ).count();

        return elapsed_conversion;
    }

    /** Periodic timer that allows for triggers at regular intervals
     *
     * By default the timer will just restart when the 'triggered()' is
     * called. With 'drift_compensation = true' the timer will adjust itself to
     * run on fixed intervals since the timer was started, ie if 'update_rate'
     * is 50 ms and the time since the last update is 70 ms, the next update
     * will be 30ms away instead of 50 ms */
    struct time_periodic
    {
        time_monotonic reference_time;
        time_monotonic trigger_time;
        chrono::nanoseconds update_rate;
        /// Descrepency between check time and trigger_time
        chrono::nanoseconds drift;
        /// Inactive timers will never trigger reguardless of how much time has passed
        bool active = false;
        /** Attempt to automatically correct for unstable trigger timing, if the
         * check rate is too slow, or if the timing is off it may skip
         * reasonable triggers. Try to adjust the trigger_time to compensate for
         * this. (UNUSED) */
        bool drift_compensation = false;

        time_periodic( chrono::nanoseconds _update_rate )
        {
            reference_time = time_now();
            trigger_time = reference_time + _update_rate;
            update_rate = _update_rate;
            active = true;
        }

        /** Check to see if timer triggered or not
            DEPRECEATED */
        bool
        triggered()
        {
            time_monotonic check_time = time_now();
            if (active && check_time > trigger_time)
            {
                drift = chrono::nanoseconds(check_time - trigger_time);
                chrono::nanoseconds elapsed = check_time - reference_time;
                chrono::nanoseconds next_trigger_offset = update_rate - (elapsed % update_rate);
                trigger_time = check_time + next_trigger_offset;
                return true;
            }
            return false;
        }

        bool check_restart()
        {
            time_monotonic check_time = time_now();
            if (active && check_time > trigger_time)
            {
                drift = chrono::nanoseconds(check_time - trigger_time);
                chrono::nanoseconds elapsed = check_time - reference_time;
                chrono::nanoseconds next_trigger_offset = update_rate - (elapsed % update_rate);
                trigger_time = check_time + next_trigger_offset;
                return true;
            }
            return false;
        }

        operator bool()
        {   return this->check_restart(); }
    };

    /* Log sink for primitive time types: inline stdout print.
     * Header-only by construction (no link dependency); the fat
     * g_logger routing is deliberately not used here. */
    inline void time_log_message( const char* category,
        const std::string& message )
    {
        std::printf( "[%s] %s\n", category, message.c_str() );
    }

    /* Fixed-capacity text. Constexpr-constructible from C-string
     * literals; std::string copies (non-constexpr). Longer input
     * truncates. */
    struct time_string
    {
        static constexpr time_i64 capacity = 40;
        char text[capacity] = {};

        constexpr time_string() = default;

        constexpr time_string( const char* arg )
        {
            time_i64 i_copy = 0;
            if (arg != nullptr)
            {
                while (arg[i_copy] != '\0' && i_copy < capacity - 1)
                {
                    text[i_copy] = arg[i_copy];
                    ++i_copy;
                }
            }
            text[i_copy] = '\0';
        }

        time_string( const std::string& arg )
            : time_string( arg.c_str() )
        {}

        constexpr auto size() const -> time_i64
        {
            time_i64 i_total = 0;
            while (text[i_total] != '\0') { ++i_total; }
            return i_total;
        }

        constexpr auto c_str() const -> const char*
        {   return text; }

        constexpr auto operator[]( time_i64 i_index ) const -> char
        {   return text[i_index]; }

        constexpr auto operator+=( char arg ) -> time_string&
        {
            time_i64 i_write = size();
            if (i_write < capacity - 1)
            {
                text[i_write] = arg;
                text[i_write + 1] = '\0';
            }
            return *this;
        }

        constexpr auto operator+=( const char* arg ) -> time_string&
        {
            if (arg == nullptr) { return *this; }
            time_i64 i_read = 0;
            while (arg[i_read] != '\0') { *this += arg[i_read]; ++i_read; }
            return *this;
        }

        constexpr auto operator+=(
            const time_string& arg ) -> time_string&
        {
            time_i64 i_read = 0;
            while (arg.text[i_read] != '\0')
            {
                *this += arg.text[i_read];
                ++i_read;
            }
            return *this;
        }
    };

    constexpr auto time_string_append_u64( char* buffer,
        time_i64& i_write, time_u64 value ) -> void
    {
        char digits[20] = {};
        time_i64 i_digit = 0;
        if (value == 0) { digits[i_digit++] = '0'; }
        while (value > 0)
        {
            digits[i_digit] = static_cast<char>( '0' + value % 10 );
            ++i_digit;
            value /= 10;
        }
        while (i_digit < 3) { digits[i_digit++] = ' '; }
        while (i_digit > 0)
        {
            --i_digit;
            if (i_write < time_string::capacity - 1)
            {
                buffer[i_write] = digits[i_digit];
                ++i_write;
            }
        }
        buffer[i_write] = '\0';
    }

    /* "[ms us ns]" elapsed text, formatted in a constexpr pass. */
    constexpr auto make_time_string( time_u64 elapsed_ns ) -> time_string
    {
        time_u64 milliseconds = elapsed_ns / 1'000'000;
        time_u64 remainder_ns = elapsed_ns % 1'000'000;
        time_u64 microseconds = remainder_ns / 1'000;
        time_u64 nanoseconds = remainder_ns % 1'000;

        time_string result;
        result += '[';
        time_i64 i_write = result.size();
        time_string_append_u64( result.text, i_write, milliseconds );
        result += ' ';
        i_write = result.size();
        time_string_append_u64( result.text, i_write, microseconds );
        result += ' ';
        i_write = result.size();
        time_string_append_u64( result.text, i_write, nanoseconds );
        result += " ns]";
        return result;
    }

    struct time_stopwatch
    {
        /// How many times the stopwatch was started
        time_u64 counter = 0;
        chrono::nanoseconds clock = {};
        time_string name;
        time_string description;
        monotonic_time start_time = {};
        bool running = false;
        bool stopped = false;

        /* Autostarts unless `autostart_no` (idle watches for
         * time_scope accumulation / manual start). */
        time_stopwatch( time_string _name,
            time_string _description = "",
            bool autostart_no = false )
            : name( _name ), description( _description )
        {
            if (!autostart_no) { start(); }
        }

        void start()
        {
            start_time = time_now();
            running = true;
            stopped = false;
        }

        void report()
        {
            time_string elapsed = make_time_string(
                static_cast<time_u64>( clock.count() ) );
            char buffer[128] = {};
            std::snprintf( buffer, sizeof( buffer ),
                "%s [%s] %s", elapsed.c_str(), name.c_str(),
                description.c_str() );
            time_log_message( "Tachyon Profiler", buffer );
            std::fflush( stdout );
            stopped = true;
        }

        /* Stop: folds any running interval into `clock` (bumps
         * `counter`, same as an exiting time_scope), then reports
         * and marks `stopped`. Idle stop (never started) is a
         * silent no-op; the destructor still reports externally
         * accumulated time (time_scope path). `start()` re-arms. */
        void stop()
        {
            if (stopped || running == false) { return; }

            clock += chrono::duration_cast<chrono::nanoseconds>(
                time_now() - start_time );
            ++counter;
            running = false;
            report();
        }

        ~time_stopwatch()
        {
            if (stopped) { return; }
            if (running) { stop(); return; }
            report();
        }
    };

} // namespace tyon
