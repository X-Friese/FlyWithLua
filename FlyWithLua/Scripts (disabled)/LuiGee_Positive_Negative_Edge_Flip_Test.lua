-- ============================================================================
-- FlyWithLua: LuiGee Positive Negative Edge Flip Test
-- William R. Good (SparkerInVR) 12-13-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_Positive_Negative_Edge_Flip_Test.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

----------------------------------- Variables ----------------------------------
-- Change TEST_BUTTON to match a button on your joystick or switch panel.
-- Tip: Run "Plugins > FlyWithLua > Macros > Show joystick button numbers"
-- (or check initial_assignments.txt) to find your button number.
local TEST_BUTTON = 320

local my_int = create_dataref_table("FlyWithLua/custom/my_int", "Int")

create_positive_edge_flip(TEST_BUTTON, "FlyWithLua/custom/my_int", 0, 25, 100)
create_negative_edge_flip(TEST_BUTTON, "FlyWithLua/custom/my_int", 0, 100, 25)

local wnd = create_luigee_window({
    id           = "luigee_test_buttons",
    title        = "LuiGee Test Buttons",
    chrome       = "widget",
    width        = 300,
    height       = 200,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_luigee_edge_flip_test/panel/toggle",
    command_desc = "Toggle LuiGee Edge Flip Test",
    macro        = "LuiGee Edge Flip Test",
    on_build     = function(self)
        imgui.TextUnformatted(string.format("FlyWithLua/custom/my_int = %d", my_int[0]))
        if button(TEST_BUTTON) then
            imgui.TextUnformatted(string.format("Button %d pressed", TEST_BUTTON))
        else
            imgui.TextUnformatted(string.format("Button %d released", TEST_BUTTON))
        end
    end,
})
