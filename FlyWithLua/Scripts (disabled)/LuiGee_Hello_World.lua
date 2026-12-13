-- ============================================================================
-- FlyWithLua: LuiGee Hello World Demo
-- William R. Good (SparkerInVR) 12-12-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_Hello_World.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

local wnd = create_luigee_window({
    id           = "luigee_hello_world",
    title        = "LuiGee Hello World",
    chrome       = "widget",
    width        = 275,
    height       = 200,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_luigee_hello_world/panel/toggle",
    command_desc = "Toggle LuiGee Hello World Demo",
    macro        = "LuiGee Hello World Demo",
    on_build     = function(self)
        imgui.TextUnformatted("Hello World")
    end,
})
