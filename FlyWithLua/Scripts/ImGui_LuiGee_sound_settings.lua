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
local rep_is_int  = false
if dr_rep_wind then
    local dt = XPLMGetDataRefTypes(dr_rep_wind) or 0
    -- Use int only if xplmType_Int (1) is set and xplmType_Float (2) is not
    rep_is_int = (dt % 2 == 1) and (math.floor(dt / 2) % 2 == 0)
end

local mixer_flags = (imgui.KnobFlags and (imgui.KnobFlags.ValueBelow + imgui.KnobFlags.ShowTicks)) or 12

-- Channels displayed across 2 balanced rows; adding optional aircraft channels
-- (like SimCoders REP wind) automatically grows the window wider, not taller.
local channels = {
    { label = "MSTR",    dr = dr_master,   def = 0.85, tip = "**Master Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "ACFEXT",  dr = dr_exterior, def = 0.60, tip = "**Aircraft Exterior Volume** -- Mute detent below 5%%; double-click resets to 60%%." },
    { label = "ACFINT",  dr = dr_interior, def = 0.85, tip = "**Aircraft Interior Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "PILOT",   dr = dr_pilot,    def = 0.85, tip = "**Pilot Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "COPILOT", dr = dr_copilot,  def = 0.85, tip = "**Co-Pilot Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "RADIO",   dr = dr_radio,    def = 0.85, tip = "**Radio Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "ENVIRO",  dr = dr_enviro,   def = 0.85, tip = "**Environment Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
    { label = "UI",      dr = dr_ui,       def = 0.85, tip = "**UI Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%." },
}
if dr_rep_wind then
    channels[#channels + 1] = {
        label  = "REP",
        dr     = dr_rep_wind,
        def    = 85.0,
        is_rep = true,
        tip    = "**REP Wind Volume** -- Roll wheel or drag. Step below 5%% to mute; double-click for 85%%.",
    }
end

local row1_n = 4
local row2_n = #channels - row1_n
local cols   = math.max(row1_n, row2_n) -- 4+4 (8 channels -> 328px), 4+5 (9 w/ REP -> 400px)

local function draw_knob(ch)
    if not ch or not ch.dr then return end
    local use_int = ch.is_rep and rep_is_int
    local val  = use_int and XPLMGetDatai(ch.dr) or XPLMGetDataf(ch.dr)
    local vmin = ch.is_rep and 5.0 or 0.05
    local vmax = ch.is_rep and 100.0 or 1.0
    local step = ch.is_rep and 5.0 or 0.05
    local chg, nv = imgui.DimmerKnob(ch.label, val, vmin, vmax, ch.def, "%.0f%%", 0, step, true, 0.0, mixer_flags)
    if imgui.TimedTooltip and imgui.TimedTooltip.TextMD then
        imgui.TimedTooltip.TextMD(ch.tip)
    end
    if chg then
        if use_int then
            XPLMSetDatai(ch.dr, math.floor(nv + 0.5))
        else
            XPLMSetDataf(ch.dr, nv)
        end
    end
end

create_luigee_window({
    id           = "luigee_sound_settings",
    title        = "LuiGee Sound Settings",
    chrome       = "widget",
    width        = 40 + cols * 72,
    height       = 252,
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

        local zoom  = (wnd and wnd.get_zoom and wnd:get_zoom()) or 1.0
        local pad_x = math.floor(12 * zoom + 0.5)
        local pad_y = math.floor(4 * zoom + 0.5)
        local col_w = math.floor(72 * zoom + 0.5)

        imgui.Dummy(0, pad_y)
        imgui.SetCursorPosX(pad_x)
        if imgui.SmallText then
            imgui.SmallText("Wheel / Drag  (Double-click resets):")
        else
            imgui.TextUnformatted("Wheel / Drag (Double-click resets):")
        end
        imgui.Spacing()

        -- One PushItemWidth() aligns every stacked label, circular dial, and % readout dead-center!
        if imgui.PushItemWidth then imgui.PushItemWidth(col_w) end

        -- Row 1 (always MSTR, ACFEXT, ACFINT, PILOT; centered when Row 2 is wider)
        local row1_x = pad_x + math.floor((cols - row1_n) * col_w * 0.5 + 0.5)
        imgui.SetCursorPosX(row1_x)
        for i = 1, row1_n do
            if i > 1 then imgui.SameLine(0, 0) end
            draw_knob(channels[i])
        end

        imgui.Spacing()
        imgui.Separator()
        imgui.Spacing()

        -- Row 2 (always COPILOT, RADIO, ENVIRO, UI [, REP]; centered if Row 1 is wider)
        local row2_x = pad_x + math.floor((cols - row2_n) * col_w * 0.5 + 0.5)
        imgui.SetCursorPosX(row2_x)
        for i = row1_n + 1, #channels do
            if i > row1_n + 1 then imgui.SameLine(0, 0) end
            draw_knob(channels[i])
        end

        if imgui.PopItemWidth then imgui.PopItemWidth() end
    end,
})
