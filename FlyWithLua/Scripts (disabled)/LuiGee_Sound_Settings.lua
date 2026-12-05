-- LuiGee XP12 Sound Settings (Modern Managed-Window Example)
-- Demonstrates create_luigee_window() with compact "widget" chrome, live Glass
-- (95% first-run default), Theme/Opacity/Zoom popover, fixed aspect ratio with
-- proportional zoom scaling, automatic command + macro registration, and
-- per-window persistence in Output/preferences/FlyWithLua/luigee_sound_settings_prefs.ini.

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("FlyWithLua: LuiGee_Sound_Settings.lua requires FlyWithLua v2.8.25+.")
    return
end

dataref("lg_master_vol",    "sim/operation/sound/master_volume_ratio",   "writable")
dataref("lg_exterior_vol",  "sim/operation/sound/exterior_volume_ratio", "writable")
dataref("lg_interior_vol",  "sim/operation/sound/interior_volume_ratio", "writable")
dataref("lg_pilot_vol",     "sim/operation/sound/pilot_volume_ratio",    "writable")
dataref("lg_copilot_vol",   "sim/operation/sound/copilot_volume_ratio",  "writable")
dataref("lg_radio_vol",     "sim/operation/sound/radio_volume_ratio",    "writable")
dataref("lg_enviro_vol",    "sim/operation/sound/enviro_volume_ratio",   "writable")
dataref("lg_ui_vol",        "sim/operation/sound/ui_volume_ratio",       "writable")

local has_rep_wind = (XPLMFindDataRef("simcoders/rep/settings/wind_volume") ~= nil)
if has_rep_wind then
    dataref("lg_rep_wind_vol", "simcoders/rep/settings/wind_volume", "writable")
end

local function draw_vol_slider(id, label, val)
    imgui.SetNextItemWidth(-1)
    local fmt = label .. ": %.0f%%"
    local changed, next_pct
    if imgui.MouseWheelSliderFloat then
        changed, next_pct = imgui.MouseWheelSliderFloat(id, val * 100.0, 0.0, 100.0, fmt, 0, 5.0)
    else
        changed, next_pct = imgui.SliderFloat(id, val * 100.0, 0.0, 100.0, fmt)
    end
    if imgui.TimedTooltip and imgui.TimedTooltip.TextMD then
        imgui.TimedTooltip.TextMD("**%s (`%.0f%%`)**\n\nScroll mouse wheel or drag to adjust volume.", label, val * 100.0)
    end
    if changed then
        return math.max(0.0, math.min(1.0, next_pct * 0.01))
    end
    return val
end

create_luigee_window({
    id           = "luigee_sound_settings",
    title        = "XP12 Sound Settings",
    chrome       = "widget",
    width        = 320,
    height       = has_rep_wind and 290 or 260,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "FlyWithLua/LuiGee/sound_settings",
    command_desc = "Toggle LuiGee XP12 Sound Settings widget",
    macro        = "LuiGee XP12 Sound Settings",
    on_build     = function(wnd)
        lg_master_vol   = draw_vol_slider("##mv",  "Master Volume",     lg_master_vol)
        lg_exterior_vol = draw_vol_slider("##aev", "Aircraft Exterior", lg_exterior_vol)
        lg_interior_vol = draw_vol_slider("##aiv", "Aircraft Interior", lg_interior_vol)
        lg_pilot_vol    = draw_vol_slider("##pv",  "Pilot",             lg_pilot_vol)
        lg_copilot_vol  = draw_vol_slider("##cv",  "Co-Pilot",          lg_copilot_vol)
        lg_radio_vol    = draw_vol_slider("##rv",  "Radio",             lg_radio_vol)
        lg_enviro_vol   = draw_vol_slider("##ev",  "Environment",       lg_enviro_vol)
        lg_ui_vol       = draw_vol_slider("##uv",  "User Interface",    lg_ui_vol)

        if has_rep_wind then
            imgui.SetNextItemWidth(-1)
            local ch, nv
            if imgui.MouseWheelSliderInt then
                ch, nv = imgui.MouseWheelSliderInt("##wv", lg_rep_wind_vol, 0, 100, "REP Wind: %d%%", 0, 5)
            else
                ch, nv = imgui.SliderInt("##wv", lg_rep_wind_vol, 0, 100, "REP Wind: %d%%")
            end
            if ch then lg_rep_wind_vol = nv end
        end
    end,
})
