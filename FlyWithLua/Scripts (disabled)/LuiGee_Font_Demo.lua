-- ============================================================================
-- FlyWithLua: LuiGee Font Demo
-- William R. Good (SparkerInVR) 12-12-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_Font_Demo.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

local wnd = create_luigee_window({
    id           = "luigee_font_demo",
    title        = "LuiGee Font Demo",
    chrome       = "widget",
    width        = 300,
    height       = 200,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_luigee_font_demo/panel/toggle",
    command_desc = "Toggle LuiGee Font Demo",
    macro        = "LuiGee Font Demo",
    on_build     = function(self)
        if imgui.PushFont then imgui.PushFont("Roboto-Regular-13") end
        imgui.TextUnformatted("Roboto-Regular-13")
        if imgui.PopFont then imgui.PopFont() end

        if imgui.PushFont then imgui.PushFont("Roboto-Regular-16") end
        imgui.TextUnformatted("Roboto-Regular-16")
        if imgui.PopFont then imgui.PopFont() end

        if imgui.PushFont then imgui.PushFont("Roboto-Regular-20") end
        imgui.TextUnformatted("Roboto-Regular-20")
        if imgui.PopFont then imgui.PopFont() end
    end,
})
