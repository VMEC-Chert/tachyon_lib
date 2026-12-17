
#include "include_tachyon_lib_core.h"

#if (REFLECTION_PLATFORM_LINUX)

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <poll.h>
#include <termios.h>

namespace platform
{
    #include <uuid/uuid.h>
}

namespace fs = std::filesystem;

namespace tyon
{

    extern linux_context* g_linux = nullptr;
/** NOTE: This is passed to at-exit, we don't know when this is called so we're using static memory
    NOTE: This is an internal state we don't need to expose it */
    static termios linux_original_terminal_mode;
    static bool linux_original_terminal_mode_valid = false;

    auto file_self_directory() -> fpath
    {
        fpath result;
        result = fs::canonical( "/proc/self/exe" );
        result = result.parent_path();
        return result;
    }

    auto file_self_filename() -> fpath
    {
        fpath result;
        result = fs::canonical( "/proc/self/exe" );
        return result;
    }

    fresult
    file_write_binary( file* arg )
    {
        fstring filename = arg->filename.string();
        /** O_DSYNC - Don't return from the function until the data AND metadata is actually written.
            O_DIRECT - minimize caching effects, needs to be paired with O_SYNC or DSYNC.
            O_CREAT - create file if it doesn't exist already
            0664 - provide octal rw-rw---- permissions. read/write for group and owner*/
        i32 fd = open( filename.c_str(), O_CREAT | O_RDWR | O_DIRECT | O_DSYNC, 0664 );
        if (fd == -1)
        {   TYON_ERRORF( "Failde to open file for writing '{}'", arg->filename.string() );
            return false;
        }

        u32 prot_flags = (PROT_READ | PROT_WRITE);
        // MAP_SHARED is mandatory for file writes.
        u32 map_flags = (MAP_SHARED | MAP_POPULATE);
        u64 map_size = arg->memory.size;

        {
            PROFILE_SCOPE( "File Map All" );
            // Can't get effective error vlaues from ftruncate for some reason
            i32 resize_ok = ftruncate( fd, arg->memory.size );
            if (resize_ok != 0)
            {   TYON_ERRORF( "Failed to resize file when trying to write file data '{}'",
                            arg->filename.string() );
                close( fd );
                return false;
            }
            void *address = mmap( nullptr, map_size, prot_flags, map_flags, fd, 0x0 );
            if (address != reinterpret_cast<void*>(-1))
            {
                PROFILE_SCOPE( "File Map Copy" );
                memory_copy_raw( address, arg->memory.data, arg->memory.size );
                munmap( address, map_size );
            }
            else 
            {   TYON_ERRORF( "Failed to map file for reading '{}'", arg->filename.string() );
                close( fd );
                return false;
            }
            close( fd );
        }
        TYON_LOGF( "Write file '{}' occupying {} logical bytes", arg->filename, arg->memory.size );
        return true;
    }

    fresult
    file_write_binary_posix( file* arg )
    {
        fstring filename = arg->filename.string();

        // Overwrite pre-existing file completely
        i32 fd = open( filename.c_str(), 0x0, O_WRONLY );
        ERROR_GUARD( fd > 0, "Failed to open file" );
        u64 bytes_written = write( fd, arg->memory.data, arg->memory.size );
        bool write_ok = (i32(bytes_written) >= arg->memory.size);

        // Cleanup
        close( fd );
        if (write_ok)
        { TYON_LOG( fmt::format( "Wrote binary file '{}'", arg->filename ) ); }
        else
        { TYON_LOG( "Failed to write binary file '{}'", arg->filename  ); }
        ERROR_GUARD( write_ok, "File wrote less than full data or failed" );


        return write_ok;
    }

    PROC file_home_directory() -> fstring
    {
        fstring env_name = "HOME";
        char* home_path = getenv( env_name.c_str() );
        if (home_path == nullptr)
        {   TYON_BASE_ERROR(
                "Tachyon Linux", "Error reading home home directory environment variable" );
            return {};
        }
        fstring result = fs::canonical( home_path ).string();
        return result;
    }

    /* uuid v4 */
    u128
    uuid_generate()
    {
        // TODO: Maybe check '/proc/sys/kernel/random/entropy_avail' before stalling on entropy check...
        platform::uuid_t generated;
        platform::uuid_generate( generated );
        u128 result = {};
        u128 empty = {};
        memory_copy_unsafe<u128>( &result, &generated, 1 );
        ERROR_GUARD( memory_different( result, empty ),
                     "Something is wrong if this a UUID comes back null" );

        return result;
    }

    fresult
    thread_self_name( fstring name )
    {
        pthread_setname_np( pthread_self(), name.c_str() );
        if ((name.size() + 1) >= 16)
        {
            TYON_ERROR(
                "pthread doesn't support names large than 16 including the null terminator" );
            return false;
        }
        return true;
    }

    fresult
    thread_self_background_priority()
    {
        bool result;
#if (REFLECTION_PLATFORM_LINUX)
        errno = 0;
        nice(19);
        result = bool(errno);

#endif // REFLECTION_COMPILER_CLANG
        return result;
    }

    system_info
    system_info_fetch()
    {
        system_info result = {};
        return result;
    }

    static bool _register_subsystem_1 = subsystem_register(
        "tachyon.linux"_pstr, { "tachyon.library"_pstr, } );
    PROC platform_init() -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        subsystem_start_guaranteed( "tachyon.linux"_pstr );
        g_linux = memory_allocate<linux_context>(1);

        termios new_terminal_mode {};
        i32 get_bad = tcgetattr( STDIN_FILENO, &new_terminal_mode );
        if (get_bad == -1)
        {
            TYON_ERROR( "Linux: Failed to get terminal mode" );
        }
        else
        {
            // Save original terminal mode
            linux_original_terminal_mode = new_terminal_mode;
            // Mask off echo flag and canonical (line buffering)
            new_terminal_mode.c_lflag &= ~(ECHO | ICANON);

            // NOTE: TCSAFLUSH just means delay applying actions until a flush, we
            // don't really care that much what it is currently
            i32 set_bad = tcsetattr( STDIN_FILENO, TCSAFLUSH, &new_terminal_mode );
            if (set_bad == -1)
            {   TYON_ERROR( "Linux: Failed to set linux console mode to no-echo" );
            }
            else
            {
                atexit( linux_restore_terminal_mode );
            }
            linux_original_terminal_mode_valid = (set_bad != -1) && (get_bad != -1);
        }

        // Set terminal mode to non-blocking reads
        int flags = fcntl( STDIN_FILENO, F_GETFL, 0 );
        fcntl( STDIN_FILENO, F_SETFL, flags | O_NONBLOCK );

        setvbuf(stdout, nullptr, _IONBF, 0);

        return true;
    }

    PROC console_input_available() -> fresult
    {
        PROFILE_SCOPE_FUNCTION();
        pollfd poll_args {};
        poll_args.fd = STDIN_FILENO;
        // Ask if any new input has arrived
        poll_args.events = POLLIN;

        i32 timeout_ms = 0;
        i32 poll_args_n = 1;
        i32 poll_result = poll( &poll_args, nfds_t(poll_args_n), timeout_ms );
        bool result = (poll_result != -1) && (poll_args.revents & POLLIN);
        return result;
    }

    PROC console_read_input_nonblocking() -> monad<fstring>
    {
        PROFILE_SCOPE_FUNCTION();
        char buf[1024] = {};
        bool unread_input = console_input_available();
        i32 i_limit = 1000;
        // NOTE: Less than 1024 to kepe null characters
        i32 i=0;
        if (unread_input)
        {
            // We should've set the console mode to non-blockign so it should be oaky to do this
            fgets( buf, i_limit, stdin );
        }
        // NOTE: Extremely slow compared to fgets.
        // int read_bytes = read( STDIN_FILENO, buf.data(), 100 );

        if (i >= i_limit)
        {   TYON_ERRORF( "Console input exceeded limit of {} bytes", i_limit ); }

        monad<fstring> result;
        result.value = buf;
        result.error = result.value.size() == 0;

        // if (bytes_read)
        // {
        //     fmt::print( "Bytes read from console: {}\n", result.value.size());
        //     TYON_LOGF( "Console Input: {} Last Char: {} ASCII CharCode: {}",
        //                result.value, result.value.back(), (int)result.value.back() );
        // }
        return result;
    }

    PROC linux_restore_terminal_mode() -> void
    {
        i32 set_bad = tcsetattr( STDIN_FILENO, TCSAFLUSH, &linux_original_terminal_mode );
        if (set_bad == -1)
        {   TYON_ERROR( "Linux: Failed to restore linux console mode" ); }
    }


}

#endif // REFLECTION_PLATFORM_LINUX
