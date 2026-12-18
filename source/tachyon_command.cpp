

namespace tyon
{
    static bool _register_subsystem_1 = subsystem_register(
        "tachyon.command" ,{ "tachyon.library" } );
    extern command_context* g_command = nullptr;

    // NOTE: Green color by default
    #define TYON_COMMAND_ANSI_COLOR "\x1b[32m"
    #define TYON_COMMAND_ANSI_RESET "\x1b[0m"

    PROC command_print_q( fstring message ) -> void
    {
        fmt::print( TYON_COMMAND_ANSI_COLOR "{}" TYON_COMMAND_ANSI_RESET, message );
    }

    PROC command_init() -> fresult
    {
        auto subsystem_info = subsystem_start_guaranteed( "tachyon.command" );
        g_command = memory_allocate<command_context>(1);
        if (g_command == nullptr)
        {   TYON_ERROR( "Failed to initialize command subsystem" );
            return false;
        }

        // Create some default commands
        g_command->command_string_queue.change_allocation( 50 );
        command command_1 = {
            .type = e_command::execute,
            .name = "list",
            .description = "list out all known console commands",
            .aliases = { "help" },
            .on_trigger = command_list_commands
        };
        g_command->c_list = command_add( &command_1 );

        g_command->c_log_debug_break = command_property_register(
            "log_debug_break", e_primitive::integer_,
            dynamic_primitive_from_string( e_primitive::integer_, "0" ) );

        return true;
    }

    /* Internal append shared by all registration paths. */
    static
    PROC command_add_internal( command* arg ) -> uid
    {
        command* stored = entity_allocate_array( &g_command->command_list );
        *stored = *arg;
        stored->id = uuid_generate();
        arg->id = stored->id;
        return stored->id;
    }

    PROC command_add( command* arg ) -> uid
    {
        bool invalid_type = (arg->type == e_command::none || arg->type == e_command::any);

        if (invalid_type)
        {   TYON_ERROR( "Tried to add command with invalid type"); return uid {}; }

        bool hand_built_property = (arg->type == e_command::property);
        if (hand_built_property)
        {
            TYON_ERROR( "Hand-built property command; prefer "
                        "command_property_register" );
        }
        return command_add_internal( arg );
    }

    /* -- Command properties (thin scaffold impl) -- */

    PROC command_property_search_id_array( uid id ) -> command_property*
    {   return entity_search_id_array( &g_command->properties, id ).match; }

    PROC command_property_search_name_array( fstring name ) -> command_property*
    {   return entity_search_name_array( &g_command->properties, name ).match; }

    PROC command_property_register(
        fstring name,
        e_primitive value_type,
        dynamic_primitive initial_value,
        generic_procedure<void( command_property* )> on_change ) -> uid
    {
        bool empty_name = name.empty();
        bool bad_type = (value_type == e_primitive::none ||
                         value_type == e_primitive::any ||
                         value_type == e_primitive::pointer_);
        bool type_mismatch = (initial_value.type != e_primitive::none &&
                              initial_value.type != value_type);
        if (empty_name || bad_type || type_mismatch)
        {
            TYON_ERRORF( "Invalid property registration: {}", name );
            return uid {};
        }

        bool duplicate =
            (command_property_search_name_array( name ) != nullptr);
        if (duplicate)
        {
            TYON_ERRORF( "Duplicate property name: {}", name );
            return uid {};
        }

        command_property* record =
            entity_allocate_array( &g_command->properties, name );
        record->name = name;
        record->value_type = value_type;
        record->value = initial_value;
        record->on_change = on_change;
        if (record->value.type == e_primitive::none)
        {
            record->value = dynamic_primitive_from_string(
                value_type, fstring{} );
        }

        command auto_command;
        auto_command.type = e_command::property;
        auto_command.name = name;
        auto_command.property_id = record->id;
        command_add_internal( &auto_command );
        return record->id;
    }

    PROC command_property_get( uid id ) -> monad<dynamic_primitive>
    {
        monad<dynamic_primitive> result;
        command_property* record = command_property_search_id_array( id );
        bool missing = (record == nullptr);
        if (missing) { result.error = true; return result; }
        result.value = record->value;
        return result;
    }

    /* why: value mechanics (parse/format/typed access) stay on
     * dynamic_primitive; this only resolves the record, enforces
     * its declared type, and fires on_change. */
    PROC command_property_set( uid id, dynamic_primitive value ) -> fresult
    {
        command_property* record = command_property_search_id_array( id );
        bool missing = (record == nullptr);
        if (missing) { return false; }
        bool type_mismatch = (value.type != record->value_type);
        if (type_mismatch) { return false; }
        record->value = value;
        if (record->on_change.enabled) { record->on_change( record ); }
        return true;
    }



    PROC command_list_commands( command* arg ) -> void
    {
        i64 i_limit = g_command->command_list.size();
        // Log it twice because it needs to go to stdout too
        TYON_LOG( "Listing all known commands" );
        fmt::print( "Listing all known commands \n" );
        command* x_command = nullptr;
        for (i64 i=0; i < i_limit; ++i)
        {
            x_command = &g_command->command_list[i];
            auto name = x_command->name;
            auto description = fstring(x_command->description);
            TYON_LOGF( "\t{} | {:<20}", name, description );
            fmt::print( "\t{} | {:<20}\n", name, description );
        }
    }

    PROC command_ansi_control( ansi_control type, i32 arg, i32 arg2 ) -> void
    {
        /** NOTE: Windows supports only the \x1b ANSI escape code and Linux supports both that and \033 */
        fstring code;
        // Windows is insanely slow and ansi clear line causes flickering
        fstring line_clear_entire_code;
        if constexpr (REFLECTION_PLATFORM_LINUX)
        {   line_clear_entire_code = "\x1b[2K";}
        else
        {   line_clear_entire_code = "\r                                                                                \r"; }

        switch (type)
        {
            case ansi_control::none: break;
            case ansi_control::any: break;
            case ansi_control::line_clear_after: break;
            case ansi_control::line_clear_before: break;
            case ansi_control::line_clear_entire: code = line_clear_entire_code; break;
            case ansi_control::cursor_move_home: code = "\x1b[0E"; break;
            case ansi_control::cursor_move_end: break;
            case ansi_control::cursor_save_store: break;
            case ansi_control::cursor_move_store: break;
            case ansi_control::cursor_move_forwards: code = fmt::format( "\x1b[{}C", arg ); break;
            case ansi_control::cursor_move_backwards: code = fmt::format( "\x1b[{}D", arg ); break;
            case ansi_control::cursor_move_up: code = fmt::format( "\x1b[{}A", arg ); break;
            case ansi_control::cursor_move_down: code = fmt::format( "\x1b[{}B", arg ); break;
            case ansi_control::reset: code = "\033[0m" ; break;
            case ansi_control::margin_top_bottom: code = fmt::format( "\033[{};{}r", arg, arg2 ); break;
            case ansi_control::scroll_up: code = fmt::format( "\033[{}S", arg ); break;
            case ansi_control::scroll_down: code = fmt::format( "\033[{}T)", arg ); break;
            default: break;
        }
        command_print_q( code );
    }

    PROC command_reset_history_state() -> void
    {
        g_command->history_search_mode = false;
        g_command->history_position = 0;
    }

    PROC command_read_console() -> void
    {
        PROFILE_SCOPE_FUNCTION();
        fstring& input = g_command->line_contents;
        fstring& input_raw = g_command->line_contents_raw;

        bool debug_run_always = false;
        monad<fstring> read_result = console_read_input_nonblocking();
        g_command->console_input = read_result.copy_default({});

        if (read_result.error)
        {   return; }
        // Append read input to line editor
        input_raw += g_command->console_input;
        input.clear();

        // Normalize non-raw input before doing anything else
        fstring tmp = input_raw;
        char x_char = 0;
        for (i32 i=0; i < input_raw.size(); ++i )
        {
            x_char = input_raw[i];
            // Skip anything that is irrelevant input or interferes output printing
            if (x_char == '\n' || x_char == '\r')
            {   continue; }

           // We must have a good character so we can add it to the string
            input.push_back( x_char );
        }

        bool useful_input = (input_raw.size() > 0);
        if (useful_input)
        {
            // NOTE: Don't forget windows uses "\n\r" for line endings

            bool temp_shared_log_window = true;
            bool do_backspace = (input_raw.size() > 1 && input_raw.back() == e_ascii::delete_);
            bool submit_command = (g_command->console_input_mode &&
                                   (input_raw.back() == '\n' || input_raw.back() == '\r'));
            bool exit_command_mode = (g_command->console_input_mode && input_raw.back() == e_ascii::escape);
            bool enter_command_mode = ( ! g_command->console_input_mode &&
                                       (input_raw.back() == '\r' ||
                                       input_raw.back() == '\n'));
            // Windows specific thing
            // It seems with virtual processing mode it should work with VT codes on both Windows too.
            u8 magic_ansi_arrow = 224;
            i32 input_raw_tail = input_raw.size() -1;
            // Arrow keys are a 2 part char so we need to check for the leading char first
            // VT code version, uses |escape, [, letter|
            bool arrow_escape = (input_raw.size() >= 3 && (
                                     (input_raw[ input_raw_tail -2 ] == e_ascii::escape) &&
                                     (input_raw[ input_raw_tail -1 ] == e_ascii::l_square_bracket)));
            static_assert( e_ascii::escape == 27);
            bool arrow_up = (arrow_escape && input[ input_raw_tail ] == 'A');
            bool arrow_down = (arrow_escape && input[ input_raw_tail ] == 'B');
            bool arrow_left = (arrow_escape && input[ input_raw_tail ] == 'D');
            bool arrow_right = (arrow_escape && input[ input_raw_tail ] == 'C');

            bool history_search_previous = (arrow_up && g_command->console_input_mode);
            // NOTE: Don't even bother trying if history is empty
            bool history_empty = (g_command->command_history.size() < 1);

            if (history_search_previous && history_empty == false)
            {
                if (g_command->history_search_mode == false)
                {
                    g_command->history_search_mode = true;
                }
                else
                {
                    ++g_command->history_position;
                }

                i64 history_size = g_command->command_history.size();
                bool reset_history_position = (g_command->history_position >= history_size);
                if (reset_history_position)
                {   g_command->history_position = 0;
                }
                i64 history_index = (history_size - 1 - g_command->history_position);
                string& previous_command = g_command->command_history[ history_index ].unprocessed;

                // Update both line contents to be the history item
                g_command->line_contents_raw = fstring(previous_command);
                g_command->line_contents = fstring(previous_command);
                // Strip arrow chars
                i64 input_size = input.size();
                input.resize( clamp_range_i64( 0, input_size, input_size - 3 ) );
                input_raw.resize( clamp_range_i64( 0, input_size, input_size - 3 ) );
            }
            else if (exit_command_mode)
            {
                // Go back to non-input mode
                g_command->console_input_mode = false;
                // Restore logger state
                g_logger->console_output_enabled = g_command->prev_console_output_enabled;
                // TODO: We should probably dump lost logs into the terminal here.

                input.clear();
                input_raw.clear();
                command_reset_history_state();
                command_print_q( "\n------------------------------\n" );
                command_print_q( "Exiting Command Mode\n" );
                return;
            }
            else if (enter_command_mode)
            {
                g_command->console_input_mode = true;
                command_print_q( "Command Mode: Please Enter Your Command: \n\r" );

                // Pause logging if it's being vommited in the same console as standard inptu
                if (temp_shared_log_window)
                {   g_command->prev_console_output_enabled = g_logger->console_output_enabled;
                    g_logger->console_output_enabled = false;
                }
                // NOTE: Remember to clear input on new command started, I forgot to do this before
                // And it left crud from the non-command input
                input.clear();
                input_raw.clear();
            }
            else if (do_backspace)
            {   // Take off the backspace + 1 character
                bool short_string_special_case = (input_raw.size() < 2);

                i64 raw_size = input_raw.size();
                i64 stripped_size = raw_size;
                char x_char = 0;
                for (i32 i=0; i < input_raw.size(); ++i)
                {
                   x_char = input_raw[ raw_size - i - 1 ];
                   bool invisible_char = (x_char == e_ascii::delete_ ||
                                          x_char == e_ascii::carriage_return ||
                                          x_char == e_ascii::line_feed);
                   if (invisible_char)
                   {    --stripped_size; }
                }
                size_t new_size = (short_string_special_case ? 0 : (input_raw.size() - 2));
                input_raw.resize( new_size );
            }
            else if (submit_command)
            {
                // Need newline on windows
                command_print_q( "\n" );
                fmt::print(  TYON_COMMAND_ANSI_COLOR "Command Submitted: {}\n\r" TYON_COMMAND_ANSI_RESET,
                             input );
                // NOTE: I stripped newline here previously but we just strip the whole command now
                g_command->command_string_queue.push_tail( input );
                input.clear();
                input_raw.clear();

                // NOTE: We used to exit command mode but it's more useful to stay in command mode
                // Reset history position state too
                command_reset_history_state();
            }

        // Normalize non-raw input before doing anything else
        tmp = input_raw;
        input.clear();
        char x_char = 0;
        for (i32 i=0; i < input_raw.size(); ++i )
        {
            x_char = input_raw[i];
            // Skip anything that is irrelevant input or interferes output printing
            if (x_char == '\n' || x_char == '\r')
            {   continue; }

            // We must have a good character so we can add it to the string
            input.push_back( x_char );
        }

        command_ansi_control( ansi_control::line_clear_entire );
        // Move beginning of line
        command_ansi_control( ansi_control::cursor_move_home );
        // NOTE: Don't echo input when not in console mode, it messes up the terminal so much
        if (g_command->console_input_mode)
        {
            fmt::print(  TYON_COMMAND_ANSI_COLOR "> {}" TYON_COMMAND_ANSI_RESET, input );
        }
        // Restore cursor position
        // go to home then move foward by visible input size + 2 for command start visuals
        command_ansi_control( ansi_control::cursor_move_home );
        command_ansi_control( ansi_control::cursor_move_forwards, input.size() + 2);
        // fflush( stdout );

        }
    }

    PROC command_proccess_commands() -> void
    {
        i64 i_limit = g_command->command_string_queue.size();
        fstring x_command;
        x_command.reserve( 100 );
        fstring x_value;
        x_value.reserve( 100 );
        string x_split;
        command_submitted x_submit;
        for (i64 i=0; i < i_limit; ++i)
        {
            // TYON_LOG( "Processing command index:", i );
            x_submit = {};
            x_command = g_command->command_string_queue[i];
            x_split = x_command;
            x_split = x_split.split_whitespace();

            x_submit.unprocessed = x_command;
            bool empty_command = (x_split.parts.size() == 0);
            if (empty_command)
            {   continue; }
            // TODO: read each string part and figure out what type of input it is
            auto command_s = entity_search_name_array(
                &g_command->command_list, x_split.parts[0].data );
            if (command_s.match_found)
            {
                auto cmd = command_s.match;
                TYON_LOGF( "Command Exists: {}", cmd->name );

                switch (cmd->type)
                {
                    case e_command::execute:
                    {   cmd->on_trigger( cmd ); break; }
                    case e_command::property:
                    {
                        // Single path: parse here, assign via the one set.
                        bool get_value = (x_split.parts.size() < 2);
                        bool set_value = (x_split.parts.size() >= 2);
                        command_property* record =
                            command_property_search_id_array( cmd->property_id );
                        bool missing = (record == nullptr);
                        if (missing) { break; }
                        if (get_value)
                        {
                            fstring text = to_string( record->value );
                            fmt::println( "Property: {} Value: {} ",
                                          cmd->name, text );
                            TYON_LOGF( "Property: {} Value: {} ",
                                       cmd->name, text );
                        }
                        else if (set_value)
                        {
                            x_value = fstring( x_split.parts[1].data, x_split.parts[1].size );
                            dynamic_primitive parsed =
                                dynamic_primitive_from_string(
                                    record->value_type, x_value );
                            bool set_ok = command_property_set(
                                cmd->property_id, parsed );
                            TYON_LOGF( "Setting value of command: {} ({})",
                                       cmd->name, set_ok );
                        }
                        break;
                    }
                    default: break;
                }
            }
            TYON_LOGF( "Command Processed: {}", x_split.parts[0].data );
            g_command->command_history.push_tail( x_submit );
        }

        // We can clear this list now
        g_command->command_string_queue.reset();
    }
}
