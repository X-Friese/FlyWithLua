-- ImGui LuiGee Sound Settings (Managed LuiGee Window Edition)
-- Original rotary knob mixer by William R. Good (@sparker256), modernized with
-- create_luigee_window() (FlyWithLua v2.8.25+): compact "widget" chrome, live
-- 95% Glass default, top-left [gear] Zoom/Theme/Glass/Opacity popover,
-- fixed aspect ratio with proportional Zoom scaling, automatic command + macro
-- registration, and per-window prefs persistence.

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("FlyWithLua: ImGui_LuiGee_sound_settings.lua requires FlyWithLua v2.8.25+.")
    return
end

local dr_master   = XPLMFindDataRef("sim/operation/sound/master_volume_ratio")
local dr_exterior = XPLMFindDataRef("sim/operation/sound/exterior_volume_ratio")
local dr_interior = XPLMFindDataRef("sim/operation/sound/interior_volume_ratio")
local dr_pilot    = XPLMFindDataRef("sim/operation/sound/pilot_volume_ratio")
local dr_copilot  = XPLMFindDataRef("sim/operation/sound/copilot_volume_ratio")
local dr_radio    = XPLMFindDataRef("sim/operation/sound/radio_volume_ratio")
local dr_enviro   = XPLMFindDataRef("sim/operation/sound/enviro_volume_ratio")
local dr_ui       = XPLMFindDataRef("sim/operation/sound/ui_volume_ratio")
local dr_rep_wind = XPLMFindDataRef("simcoders/rep/settings/wind_volume")

local mixer_flags = (imgui.KnobFlags and (imgui.KnobFlags.ValueBelow + imgui.KnobFlags.ShowTicks)) or 12

local function draw_knob_cell(col_x, label, dr, default_val, tip, is_rep)
    if not dr then return end
    if col_x then
        imgui.SetCursorPosX(col_x)
    end
    local val  = is_rep and XPLMGetDatai(dr) or XPLMGetDataf(dr)
    local vmin = is_rep and 5.0 or 0.05
    local vmax = is_rep and 100.0 or 1.0
    local step = is_rep and 1.0 or 0.02
    local chg, nv = imgui.DimmerKnob(label, val, vmin, vmax, default_val, "%.0f%%", 0, step, true, 0.0, mixer_flags)
    if imgui.TimedTooltip and imgui.TimedTooltip.TextMD then
        imgui.TimedTooltip.TextMD(tip)
    end
    if chg then
        if is_rep then
            XPLMSetDatai(dr, math.floor(nv + 0.5))
        else
            XPLMSetDataf(dr, nv)
        end
    end
end

create_luigee_window({
    id           = "luigee_sound_settings",
    title        = "LuiGee Sound Settings",
    chrome       = "widget",
    width        = 328,
    height       = dr_rep_wind and 316 or 236,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "fwl_imgui/sound_settings/show_toggle",
    command_desc = "Toggle ImGui LuiGee Sound Settings (NEW)",
    macro        = "Sound Settings (NEW LuiGee)",
    on_build     = function(wnd)
        if not imgui.DimmerKnob then
            imgui.TextUnformatted("DimmerKnob requires LuiGee / ImGee.")
            return
        end

        local zoom     = (wnd and wnd.get_zoom and wnd:get_zoom()) or 1.0
        local pad_x    = math.floor(14 * zoom + 0.5)
        local pad_y    = math.floor(5 * zoom + 0.5)
        local col_step = math.floor(72 * zoom + 0.5)

        imgui.Dummy(0, pad_y)
        imgui.SetCursorPosX(pad_x)
        if imgui.SmallText then
            imgui.SmallText("Wheel / Drag  (Double-click resets):")
        else
            imgui.TextUnformatted("Wheel / Drag (Double-click resets):")
        end
        imgui.Dummy(0, math.floor(3 * zoom + 0.5))

        -- Row 1: 4 channels
        draw_knob_cell(pad_x + col_step * 0, "MSTR", dr_master, 0.85,
            "**Master Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 1, "ACFEXT", dr_exterior, 0.60,
            "**Aircraft Exterior Volume** -- Mute detent below 5%%; double-click resets to 60%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 2, "ACFINT", dr_interior, 0.85,
            "**Aircraft Interior Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 3, "PILOT", dr_pilot, 0.85,
            "**Pilot Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")

        imgui.Dummy(0, math.floor(2 * zoom + 0.5))
        imgui.Separator()
        imgui.Dummy(0, math.floor(3 * zoom + 0.5))

        -- Row 2: 4 channels (aligned dead-center beneath Row 1)
        draw_knob_cell(pad_x + col_step * 0, "COPILOT", dr_copilot, 0.85,
            "**Co-Pilot Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 1, "RADIO", dr_radio, 0.85,
            "**Radio Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 2, "ENVIRO", dr_enviro, 0.85,
            "**Environment Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")
        imgui.SameLine(0, 0)
        draw_knob_cell(pad_x + col_step * 3, "UI", dr_ui, 0.85,
            "**UI Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.")

        if dr_rep_wind then
            imgui.Dummy(0, math.floor(2 * zoom + 0.5))
            imgui.Separator()
            imgui.Dummy(0, math.floor(3 * zoom + 0.5))
            draw_knob_cell(pad_x + col_step * 0, "REP", dr_rep_wind, 85.0,
                "**REP Wind Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.", true)
        end
    end,
})
