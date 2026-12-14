button_debug_string = "No button pressed!"
button_sniffer_active = false

function button_sniffer_start()
    button_sniffer_active = true
    if open_console_window then open_console_window() end
    if console_print then
        console_print("Joystick button sniffer ACTIVE -- press any joystick or switch button to see its number here (toggle the macro off to stop).")
    else
        print("Joystick button sniffer ACTIVE -- press any joystick or switch button.")
    end
end

function button_sniffer_stop()
    if button_sniffer_active then
        button_sniffer_active = false
        if console_print then
            console_print("Joystick button sniffer stopped.")
        end
    end
end

function button_sniffer_event_handler()
    if button_sniffer_active then
        for i = 0, 3199, 1 do
            if not last_button(i) and button(i) then
                button_debug_string = "Button no. " .. i .. " was pressed."
                if console_print then
                    console_print("Joystick <pill color=#0284c7>BTN " .. i .. "</pill> <color=#fbbf24>pressed</color>", { styled = true })
                else
                    print(button_debug_string)
                end
            end
            if last_button(i) and not button(i) then
                button_debug_string = "Button no. " .. i .. " was released."
                if console_print then
                    console_print("Joystick <pill color=#0284c7>BTN " .. i .. "</pill> <color=#f87171>released</color>", { styled = true })
                else
                    print(button_debug_string)
                end
            end
        end
    end
end

do_every_frame("button_sniffer_event_handler()")
add_macro("Show joystick button numbers", "button_sniffer_start()", "button_sniffer_stop()", "deactivate")
