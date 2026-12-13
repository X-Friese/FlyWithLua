-- ============================================================================
-- FlyWithLua: LuiGee XPLMGetMETARForAirport Demo
-- William R. Good (SparkerInVR) 12-13-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_XPLMGetMETARForAirport_Demo.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

----------------------------------- Variables ----------------------------------
local icao = "KERI"
local metar = nil

function get_airport_metar()
    if XPLMGetMETARForAirport and icao ~= "" then
        metar = XPLMGetMETARForAirport(icao)
    else
        metar = nil
    end
end

-- Fetch once at startup so the window has data right away
get_airport_metar()

local wnd = create_luigee_window({
    id           = "luigee_XPLMGetMETARForAirport_demo",
    title        = "LuiGee XPLMGetMETARForAirport Demo",
    chrome       = "widget",
    width        = 420,
    height       = 200,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_luigee_XPLMGetMETARForAirport_demo/panel/toggle",
    command_desc = "Toggle LuiGee XPLMGetMETARForAirport Demo",
    macro        = "LuiGee XPLMGetMETARForAirport Demo",
    on_build     = function(self)
        imgui.TextUnformatted("Airport ICAO:")
        imgui.SameLine()
        imgui.SetNextItemWidth(80)
        local changed, new_icao = imgui.InputText("##icao", icao, 8)
        if changed then
            icao = string.upper(new_icao:gsub("%s+", ""))
            get_airport_metar()
        end
        imgui.SameLine()
        if imgui.Button("Refresh") then
            get_airport_metar()
        end

        imgui.Separator()

        if metar and metar ~= "" then
            imgui.PushTextWrapPos(0.0)
            imgui.TextUnformatted("METAR: " .. metar)
            imgui.PopTextWrapPos()
        else
            imgui.TextUnformatted("No METAR found for " .. icao)
        end
    end,
})

do_sometimes("get_airport_metar()")
