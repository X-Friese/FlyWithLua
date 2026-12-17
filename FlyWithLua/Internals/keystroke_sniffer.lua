keystroke_debug_string = "No key pressed!"
keystroke_sniffer_active = false

local _vkey_names = {
    [0x08] = "Backspace", [0x09] = "Tab",       [0x0C] = "Clear",     [0x0D] = "Return",
    [0x1B] = "Esc",       [0x20] = "Space",     [0x21] = "PageUp",    [0x22] = "PageDown",
    [0x23] = "End",       [0x24] = "Home",      [0x25] = "Left",      [0x26] = "Up",
    [0x27] = "Right",     [0x28] = "Down",      [0x2D] = "Insert",    [0x2E] = "Delete",
    [0x6A] = "Num*",      [0x6B] = "Num+",      [0x6D] = "Num-",      [0x6E] = "Num.",
    [0x6F] = "Num/",
    [0xB0] = "=",         [0xB1] = "-",         [0xB2] = "]",         [0xB3] = "[",
    [0xB4] = "'",         [0xB5] = ";",         [0xB6] = "\\",        [0xB7] = ",",
    [0xB8] = "/",         [0xB9] = ".",         [0xBA] = "`",         [0xBD] = "NumEnter",
}

local _vkey_keycap_icons = {
    [0x25] = "\xE2\x86\x90", -- Left  -> vector arrow-left
    [0x26] = "\xE2\x86\x91", -- Up    -> vector arrow-up
    [0x27] = "\xE2\x86\x92", -- Right -> vector arrow-right
    [0x28] = "\xE2\x86\x93", -- Down  -> vector arrow-down
}

local function describe_key_plain(vkey, ckey, ctrl_down)
    -- Printable ASCII char from CKEY (except Space, which is clearer as "Space")
    if ckey and #ckey == 1 then
        local b = string.byte(ckey)
        if b == 32 then
            return "Space"
        elseif b > 32 and b <= 126 then
            return ckey
        elseif ctrl_down and b >= 1 and b <= 26 then
            -- Holding Ctrl sends ASCII control codes 0x01..0x1A for A..Z
            return string.char(b + 64)
        end
    end
    if not vkey then return nil end
    local uvk = (vkey < 0) and (vkey + 256) or vkey
    if _vkey_names[uvk] then return _vkey_names[uvk] end
    if uvk >= 0x30 and uvk <= 0x39 then return string.char(uvk) end
    if uvk >= 0x41 and uvk <= 0x5A then return string.char(uvk) end
    if uvk >= 0x60 and uvk <= 0x69 then return "Num" .. tostring(uvk - 0x60) end
    if uvk >= 0x70 and uvk <= 0x87 then return "F" .. tostring(uvk - 0x6F) end
    return nil
end

local function keycap_label_for(vkey, key_name)
    if vkey then
        local uvk = (vkey < 0) and (vkey + 256) or vkey
        if _vkey_keycap_icons[uvk] then
            return _vkey_keycap_icons[uvk]
        end
    end
    if not key_name then return nil end
    -- Physical keycaps show uppercase letters (SHIFT already has its own pill)
    if #key_name == 1 then
        return string.upper(key_name)
    end
    return key_name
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
        local opt_label = (SYSTEM == "APL") and "OPT" or "ALT"
        local plain_mods = {}
        local styled_mods = {}
        if CONTROL_KEY then
            plain_mods[#plain_mods + 1] = "CTRL"
            styled_mods[#styled_mods + 1] = "<pill color=#2563eb>CTRL</pill>"
        end
        if OPTION_KEY then
            plain_mods[#plain_mods + 1] = opt_label
            styled_mods[#styled_mods + 1] = "<pill color=#d97706>" .. opt_label .. "</pill>"
        end
        if SHIFT_KEY then
            plain_mods[#plain_mods + 1] = "SHIFT"
            styled_mods[#styled_mods + 1] = "<pill color=#16a34a>SHIFT</pill>"
        end

        local key_name = describe_key_plain(VKEY, CKEY, CONTROL_KEY)
        local keycap_text = keycap_label_for(VKEY, key_name)
        local action = tostring(KEY_ACTION)

        local plain_key = key_name and (" (" .. (#key_name == 1 and ("'" .. key_name .. "'") or key_name) .. ")") or ""
        local plain_mod_str = (#plain_mods > 0) and (" [" .. table.concat(plain_mods, " + ") .. "]") or ""
        keystroke_debug_string = string.format("Key VKEY=%d%s%s %s", VKEY, plain_key, plain_mod_str, action)

        if console_print then
            local parts = { string.format("Key <pill color=#0284c7>VKEY %d</pill>", VKEY) }
            if keycap_text then
                parts[#parts + 1] = "<key>" .. keycap_text .. "</key>"
            end
            if #styled_mods > 0 then
                local prefix = keycap_text and "+ " or ""
                parts[#parts + 1] = prefix .. table.concat(styled_mods, " + ")
            end
            if action == "pressed" then
                parts[#parts + 1] = "<color=#fbbf24>pressed</color>"
            elseif action == "repeating" then
                parts[#parts + 1] = "<color=#4ade80>repeating</color>"
            elseif action == "released" then
                parts[#parts + 1] = "<color=#f87171>released</color>"
            else
                parts[#parts + 1] = "<color=#94a3b8>" .. action .. "</color>"
            end
            console_print(table.concat(parts, " "), { styled = true })
        else
            print(keystroke_debug_string)
        end
        RESUME_KEY = true
    end
end

do_on_keystroke("keystroke_sniffer_event_handler()")
add_macro("Show keystroke numbers", "keystroke_sniffer_start()", "keystroke_sniffer_stop()", "deactivate")
