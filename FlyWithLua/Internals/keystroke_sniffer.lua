keystroke_debug_string = "No key pressed!"
keystroke_sniffer_active = false

function keystroke_sniffer_start()
    keystroke_sniffer_active = true
    if open_console_window then open_console_window() end
    if console_print then
        console_print("Keystroke sniffer ACTIVE -- press any key to see its VKEY/modifiers here (toggle the macro off to stop).")
    else
        print("Keystroke sniffer ACTIVE -- press any key.")
    end
end

function keystroke_sniffer_stop()
    if keystroke_sniffer_active then
        keystroke_sniffer_active = false
        if console_print then
            console_print("Keystroke sniffer stopped.")
        end
    end
end

function keystroke_sniffer_event_handler()
    if keystroke_sniffer_active then
        local shift_str = SHIFT_KEY and "shifted" or "unshifted"
        local opt_str   = OPTION_KEY and "option/alt down" or "option/alt up"
        local ctrl_str  = CONTROL_KEY and "ctrl down" or "ctrl up"
        local ckey_str  = (CKEY and #CKEY == 1 and string.byte(CKEY) >= 32 and string.byte(CKEY) <= 126)
            and (" ('" .. CKEY .. "')") or ""
        keystroke_debug_string = string.format(
            "Key no. %d%s (%s, %s, %s), KEY_ACTION = %s",
            VKEY, ckey_str, shift_str, opt_str, ctrl_str, tostring(KEY_ACTION)
        )
        if console_print then console_print(keystroke_debug_string) else print(keystroke_debug_string) end
        RESUME_KEY = true
    end
end

do_on_keystroke("keystroke_sniffer_event_handler()")
add_macro("Show keystroke numbers", "keystroke_sniffer_start()", "keystroke_sniffer_stop()", "deactivate")
