-- ============================================================================
-- FlyWithLua: LuiGee XPLMGetWeatherAtLocation Demo
-- William R. Good (SparkerInVR) 12-13-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_XPLMGetWeatherAtLocation_Demo.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

----------------------------------- Variables ----------------------------------
local wx = nil

function get_local_weather()
    if XPLMGetWeatherAtLocation then
        wx = XPLMGetWeatherAtLocation(LATITUDE, LONGITUDE, ELEVATION)
    else
        wx = nil
    end
end

-- Fetch once at startup so the window has data right away
get_local_weather()

local wnd = create_luigee_window({
    id           = "luigee_XPLMGetWeatherAtLocation_demo",
    title        = "LuiGee XPLMGetWeatherAtLocation Demo",
    chrome       = "widget",
    width        = 400,
    height       = 210,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_luigee_XPLMGetWeatherAtLocation_demo/panel/toggle",
    command_desc = "Toggle LuiGee XPLMGetWeatherAtLocation Demo",
    macro        = "LuiGee XPLMGetWeatherAtLocation Demo",
    on_build     = function(self)
        if wx then
            imgui.TextUnformatted(string.format("LATITUDE   %.4f", LATITUDE))
            imgui.TextUnformatted(string.format("LONGITUDE  %.4f", LONGITUDE))
            imgui.TextUnformatted(string.format("ELEVATION  %.1f m", ELEVATION))
            imgui.Separator()
            imgui.TextUnformatted(string.format("OAT:   %.1f C", wx.temperature_alt))
            imgui.TextUnformatted(string.format("Wind:  %.0f deg @ %.1f m/s", wx.wind_dir_alt, wx.wind_spd_alt))
            imgui.TextUnformatted(string.format("QNH:   %.1f hPa", wx.pressure_sl / 100.0))
        else
            imgui.TextUnformatted("No weather data available yet.")
        end
    end,
})

do_sometimes("get_local_weather()")
