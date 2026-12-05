-- ImGui LuiGee Sound Settings (Managed LuiGee Window Edition)
-- Original rotary knob mixer by William R. Good (@sparker256), modernized with
-- create_luigee_window() (FlyWithLua v2.8.25+): compact "widget" chrome, live
-- 95% Glass default, Theme / Opacity / Saturation / Zoom [gear] popover,
-- fixed aspect ratio with proportional Zoom scaling, automatic command + macro
-- registration, and per-window prefs persistence.

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("FlyWithLua: ImGui_LuiGee_sound_settings.lua requires FlyWithLua v2.8.25+.")
    return
end

dataref("master_volume",            "sim/operation/sound/master_volume_ratio",   "writable")
dataref("aircraft_exterior_volume", "sim/operation/sound/exterior_volume_ratio", "writable")
dataref("aircraft_interior_volume", "sim/operation/sound/interior_volume_ratio", "writable")
dataref("pilot_volume",             "sim/operation/sound/pilot_volume_ratio",    "writable")
dataref("copilot_volume",           "sim/operation/sound/copilot_volume_ratio",  "writable")
dataref("radio_volume",             "sim/operation/sound/radio_volume_ratio",    "writable")
dataref("enviro_volume",            "sim/operation/sound/enviro_volume_ratio",   "writable")
dataref("ui_volume",                "sim/operation/sound/ui_volume_ratio",       "writable")

local rep_wind_exists = (XPLMFindDataRef("simcoders/rep/settings/wind_volume") ~= nil)
if rep_wind_exists then
    dataref("wind_volume", "simcoders/rep/settings/wind_volume", "writable")
end

local mixer_flags = (imgui.KnobFlags and (imgui.KnobFlags.ValueBelow + imgui.KnobFlags.ShowTicks)) or 12

local function draw_knob(label, val, default_val, tip, is_rep)
    local vmin = is_rep and 5.0 or 0.05
    local vmax = is_rep and 100.0 or 1.0
    local step = is_rep and 1.0 or 0.02
    local chg, nv = imgui.DimmerKnob(label, val, vmin, vmax, default_val, "%.0f%%", 0, step, true, 0.0, mixer_flags)
    if imgui.TimedTooltip and imgui.TimedTooltip.TextMD then
        imgui.TimedTooltip.TextMD(tip)
    end
    return chg and nv or val
end

create_luigee_window({
    id           = "luigee_sound_settings",
    title        = "ImGui LuiGee Sound Settings",
    chrome       = "widget",
    width        = 415,
    height       = 265,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "fwl_imgui/sound_settings/show_toggle",
    command_desc = "Toggle ImGui LuiGee Sound Settings window",
    macro        = "ImGui LuiGee Sound Settings",
    on_build     = function(wnd)
        if not imgui.DimmerKnob then
            imgui.TextUnformatted("DimmerKnob requires LuiGee / ImGee.")
            return
        end

        local zoom = (wnd and wnd.get_zoom and wnd:get_zoom()) or 1.0
        local gap  = math.floor(14 * zoom + 0.5)

        if imgui.SmallText then
            imgui.SmallText("Hover + Wheel / Drag (Double-click to reset):")
        else
            imgui.TextUnformatted("Hover + Wheel / Drag (Double-click to reset):")
        end

        -- Row 1: 5 channels
        master_volume = draw_knob("MSTR", master_volume, 0.85,
            "**Master Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")
        imgui.SameLine(0, gap)
        aircraft_exterior_volume = draw_knob("ACFEXT", aircraft_exterior_volume, 0.60,
            "**Aircraft Exterior Volume** -- Two-step mute detent below 5%%; double-click resets to 60%%.")
        imgui.SameLine(0, gap)
        aircraft_interior_volume = draw_knob("ACFINT", aircraft_interior_volume, 0.85,
            "**Aircraft Interior Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")
        imgui.SameLine(0, gap)
        pilot_volume = draw_knob("PILOT", pilot_volume, 0.85,
            "**Pilot Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")
        imgui.SameLine(0, gap)
        copilot_volume = draw_knob("COPILOT", copilot_volume, 0.85,
            "**Co-Pilot Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")

        imgui.Separator()

        -- Row 2: 3 (+ optional REP) channels
        radio_volume = draw_knob("RADIO", radio_volume, 0.85,
            "**Radio Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")
        imgui.SameLine(0, gap)
        enviro_volume = draw_knob("ENVIRO", enviro_volume, 0.85,
            "**Environment Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")
        imgui.SameLine(0, gap)
        ui_volume = draw_knob("UI", ui_volume, 0.85,
            "**UI Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.")

        if rep_wind_exists then
            imgui.SameLine(0, gap)
            wind_volume = draw_knob("REP", wind_volume, 85.0,
                "**REP Wind Volume** -- Roll wheel or drag. Step below 5%% to click into **OFF** (mute); double-click for 85%%.", true)
        end
    end,
})
