
#pragma once
namespace tyon
{

    enum class ansi_control : i32
    {
        none = 0,
        any = 1,
        line_clear_after,
        line_clear_before,
        line_clear_entire,
        cursor_move_home,
        cursor_move_end,
        cursor_save_store,
        cursor_move_store,

        cursor_move_forwards,
        cursor_move_backwards,
        cursor_move_up,
        cursor_move_down,

        scroll_up,
        scroll_down,
        /** NOTE: Was named to margin-top-down, dunno if this is the right
         * now. It seems to be barely usable anyway */
        /* scroll_region_set, */
        /** NOTE: Requires an unreasonable amount of parameters, will leave here
         * but this very likely should be a special case */
        /* ansi_color */

        reset,
        bold_on,
        bold_off,
        faint,
        italic,
        italic_off,
        underline,
        underline_off,
        bold_underline_off,
        blink,
        blink_off,
        invert_color,
        invert_color_ff,
        /** NOTE: Hides text, potentially dangerous */
        hidden,
        hidden_off,
        /** SECTION: NOTE: Not widely supported
            https://cis106.com/bash/ANSI_escape_sequences/
        */
        strikethrough,
        primary_font,
        /** 1-9 */
        alternate_font,

        /** Simple Color Codes, more wildely supported */
        black,
        red,
        green,
        yellow,
        blue,
        magenta,
        cyan,
        white,
        /* Foreground color, 256 color or true colour **/
        color,
        /** Background color 256 color or true colour
         * 256 is not that useful, superseeded by 24-bit / truecolor. Maybe
         * be useful for compat */
        color_background,
        color_background_reset,

        // SECTION: Not widely supported
        fraktur,
        framed,
        encircles,

        /** Set Top and Bottom Margins */
        margin_top_bottom,
    };

    /** Console command types */
    enum class e_command : i32
    {
        none = 0,
        any = 1,
        /** One shot command that can run a function*/
        execute,
        /** Read or Write from a bound variable */
        property
    };

    struct command_property
    {
        uid id;
        e_primitive value_type;
        dynamic_primitive value;
        pointer<byte> custom_data;
    };

    // ??????
    // TODO: Is this supposed to be a local consumer binding for referencing a bound property? idk
    struct command_property_user
    {
    };

    /** Description of a command that can be called */
    struct command
    {
        uid id;
        e_command type;
        fstring name;
        string description;
        array<fstring> aliases;
        generic_procedure<void( command* )> on_trigger;
        command_property property;

        // State
        bool triggered = false;
    };

    struct command_submitted
    {
        string name;
        string flags;
        dynamic_primitive value {};
        string unprocessed;
        /** If a valid command was matched with then */
        uid matched_command;
    };

    struct command_context
    {
        entity_list<command_property> properties_;
        array<command_property> properties;
        /** Before processing */
        array<fstring> command_string_queue;
        /** After processing */
        array<command_submitted> command_history;
        /** All valid registered commands */
        array<command> command_list;
        fstring line_contents;
        fstring line_contents_raw;
        /** Temporary contents for console input reading */
        fstring console_input;
        i32 line_cursor = 0;
        i32 cursor_x = 0;
        i32 cursor_y = 0;

        /** Inverse walk through command history */
        i32 history_position = 0;
        bool history_search_mode = false;

        bool console_input_mode = false;
        /** Saves the state of the log variable before modifying it so we can restore it. */
        bool prev_console_output_enabled = true;

        // Default commands
        uid c_list;
        uid c_log_debug_break;
    };

    PROC command_init() -> fresult;

    PROC command_add( command* arg ) -> uid;

    PROC command_list_commands( command* arg ) -> void;

    PROC command_ansi_control( ansi_control type, i32 arg = 0, i32 arg2 = 0 ) -> void;

    /** Non-blocking stdin processing */
    PROC command_read_console() -> void;

    PROC command_reset_history_state() -> void;

    /** After commands are received we can do text processing and other such actions. */
    PROC command_proccess_commands() -> void;

    extern command_context* g_command;
}
