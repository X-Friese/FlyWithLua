-- ============================================================================
-- FlyWithLua: LuiGee Frame Times Demo
-- William R. Good (SparkerInVR) 12-12-2026
-- ============================================================================

if not SUPPORTS_FLOATING_WINDOWS or not create_luigee_window then
    logMsg("LuiGee_Frame_Times_Info.lua requires FlyWithLua v2.9.0+ with create_luigee_window().")
    return
end

----------------------------------- Variables ----------------------------------
dataref("framerate_period", "sim/time/framerate_period", "readonly")
dataref("frame_rate_period", "sim/operation/misc/frame_rate_period", "readonly")
dataref("gpu_time_per_frame_sec_approx", "sim/time/gpu_time_per_frame_sec_approx", "readonly")

local wnd = create_luigee_window({
    id           = "luigee_frame_times",
    title        = "LuiGee Frame Times",
    chrome       = "widget",
    width        = 440,
    height       = 200,
    placement    = "center",
    resizable    = false,
    visible      = false,
    command      = "my_frames_times/panel/toggle",
    command_desc = "Toggle LuiGee Frame Times Demo",
    macro        = "LuiGee Frame Times Demo",
    on_build     = function(self)
        imgui.TextUnformatted(string.format("%.4f  sim/time/framerate_period", framerate_period))
        imgui.TextUnformatted(string.format("%.4f  sim/operation/misc/frame_rate_period", frame_rate_period))
        imgui.TextUnformatted(string.format("%.4f  sim/time/gpu_time_per_frame_sec_approx", gpu_time_per_frame_sec_approx))

        local fps = (framerate_period > 0.0) and (1.0 / framerate_period) or 0.0
        imgui.TextUnformatted(string.format("%.1f  fps", fps))
    end,
})
