keystroke_debug_string = "No key pressed!"
keystroke_sniffer_active = false
keystroke_sniffer_swallow = false

local _vkey_names = {
    [0x08] = "Backspace", [0x09] = "Tab",       [0x0C] = "Clear",     [0x0D] = "Return",
    [0x1B] = "Escape",    [0x20] = "Space",     [0x21] = "PageUp",    [0x22] = "PageDown",
    [0x23] = "End",       [0x24] = "Home",      [0x25] = "Left",      [0x26] = "Up",
    [0x27] = "Right",     [0x28] = "Down",      [0x2D] = "Insert",    [0x2E] = "Delete",
    [0x6A] = "Num*",      [0x6B] = "Num+",      [0x6D] = "Num-",      [0x6E] = "Num.",
    [0x6F] = "Num/",
    [0xB0] = "=",         [0xB1] = "-",         [0xB2] = "]",         [0xB3] = "[",
    [0xB4] = "'",         [0xB5] = ";",         [0xB6] = "\\",        [0xB7] = ",",
    [0xB8] = "/",         [0xB9] = ".",         [0xBA] = "`",         [0xBD] = "NumEnter",
}

local function describe_key(vkey, ckey, ctrl_down)
    -- Printable ASCII char from CKEY (except Space, which is clearer as "Space")
    if ckey and #ckey == 1 then
        local b = string.byte(ckey)
        if b == 32 then
            return "Space"
        elseif b > 32 and b <= 126 then
            return "'" .. ckey .. "'"
        elseif ctrl_down and b >= 1 and b <= 26 then
            -- Holding Ctrl sends ASCII control codes 0x01..0x1A for A..Z
            return "'" .. string.char(b + 64) .. "'"
        end
    end
    if not vkey then return nil end
    local uvk = (vkey < 0) and (vkey + 256) or vkey
    if _vkey_names[uvk] then return _vkey_names[uvk] end
    if uvk >= 0x30 and uvk <= 0x39 then return "'" .. string.char(uvk) .. "'" end
    if uvk >= 0x41 and uvk <= 0x5A then return "'" .. string.char(uvk) .. "'" end
    if uvk >= 0x60 and uvk <= 0x69 then return "Num" .. tostring(uvk - 0x60) end
    if uvk >= 0x70 and uvk <= 0x87 then return "F" .. tostring(uvk - 0x6F) end
    return nil
end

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
        local mods = {}
        if CONTROL_KEY then mods[#mods + 1] = "CTRL" end
        if OPTION_KEY  then mods[#mods + 1] = (SYSTEM == "APL") and "OPT" or "ALT" end
        if SHIFT_KEY   then mods[#mods + 1] = "SHIFT" end
        local mod_str = (#mods > 0) and (" [" .. table.concat(mods, " + ") .. "]") or ""

        local key_name = describe_key(VKEY, CKEY, CONTROL_KEY)
        local key_str = key_name and (" (" .. key_name .. ")") or ""

        keystroke_debug_string = string.format(
            "Key VKEY=%d%s%s %s",
            VKEY, key_str, mod_str, tostring(KEY_ACTION)
        )
        if console_print then console_print(keystroke_debug_string) else print(keystroke_debug_string) end
        if keystroke_sniffer_swallow then
            RESUME_KEY = true
        end
    end
end

do_on_keystroke("keystroke_sniffer_event_handler()")
add_macro("Show keystroke numbers", "keystroke_sniffer_start()", "keystroke_sniffer_stop()", "deactivate")
