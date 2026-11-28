#ifndef FWL_WINDOW_CHROME_H_
#define FWL_WINDOW_CHROME_H_

#include "FlyWithLua.h"
#include "FlyWithLuaImGui.h"
#include "ImgWindow.h"
#include "contrib/imgee.h"

#include <XPLMDisplay.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

namespace flywithlua {

struct FWLWindowChromeState {
    bool transparentHud = false;
    float hudOpacity = 0.72f;
    int pendingPositionMode = -1;
    int savedSimL = 0;
    int savedSimT = 0;
    int savedSimR = 0;
    int savedSimB = 0;
    bool hasSavedSimGeom = false;
};

struct FWLWindowChromeConfig {
    const char* idPrefix = "FWL";
    const char* title = "FlyWithLua";
    const char* subtitle = "";
    bool showPopOut = true;
    bool showGlass = true;
};

// Call from ImgWindow::beforeBegin()
inline void ApplyWindowChromeStyle(ImgWindow& wnd, const FWLWindowChromeState& state) {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 5.0f;
    st.WindowBorderSize = 1.0f;
    const bool glassActive = state.transparentHud && wnd.IsSelfDecorated() && !wnd.IsPoppedOut();
    if (glassActive) {
        st.Colors[ImGuiCol_WindowBg].w = state.hudOpacity;
        st.Colors[ImGuiCol_ChildBg].w = state.hudOpacity * 0.62f;
        st.Colors[ImGuiCol_TitleBg].w = std::min(1.0f, state.hudOpacity + 0.14f);
        st.Colors[ImGuiCol_TitleBgActive].w = std::min(1.0f, state.hudOpacity + 0.14f);
    } else {
        st.Colors[ImGuiCol_WindowBg].w = 1.0f;
        st.Colors[ImGuiCol_ChildBg].w = 1.0f;
        st.Colors[ImGuiCol_TitleBg].w = 1.0f;
        st.Colors[ImGuiCol_TitleBgActive].w = 1.0f;
    }
}

// Call from OnFlightLoopTick() outside ImGui draw callbacks
inline void ProcessPendingWindowChromeActions(ImgWindow& wnd, FWLWindowChromeState& state) {
    if (state.pendingPositionMode < 0) {
        return;
    }
    const XPLMWindowPositioningMode targetMode =
        static_cast<XPLMWindowPositioningMode>(state.pendingPositionMode);
    state.pendingPositionMode = -1;

    if (targetMode == xplm_WindowPopOut && wnd.IsInsideSim()) {
        wnd.GetWindowGeometry(state.savedSimL, state.savedSimT, state.savedSimR, state.savedSimB);
        state.hasSavedSimGeom = (state.savedSimR > state.savedSimL && state.savedSimT > state.savedSimB);
    }

    wnd.SetWindowPositioningMode(targetMode);

    if (targetMode == xplm_WindowPositionFree && state.hasSavedSimGeom) {
        wnd.SetWindowGeometry(state.savedSimL, state.savedSimT, state.savedSimR, state.savedSimB);
    }
}

// Renders the 3-tier self-decorated chrome prototype:
//   Row 1 (~20px): [X] Close | Full-width unobstructed left-drag bar | [Pop Out]
//   Row 2:         Bold Title (left) + optional status/right controls
//   Row 3:         Subtitle (left) + Glass HUD toggle & Opacity slider (right)
// Leaves cursor positioned cleanly inside a border-inset content child so the
// outer self-resize grab zone never steals clicks from widgets or scrollbars.
// Must be paired with EndWindowChromeBody().
inline bool BeginWindowChromeBody(
    ImgWindow& wnd,
    FWLWindowChromeState& state,
    const FWLWindowChromeConfig& cfg,
    const std::function<void()>& drawRow2Right = nullptr)
{
    const bool inSimSelfResizable =
        wnd.IsInsideSim() && (wnd.GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
    const bool showDragBar = wnd.IsSelfDecorated() && !wnd.IsPoppedOut() && !wnd.IsInVR();

    const float winW = ImGui::GetWindowWidth();
    const float winH = ImGui::GetWindowHeight();
    const float padX = inSimSelfResizable ? 12.0f : 8.0f;
    const float padBot = inSimSelfResizable ? 10.0f : 6.0f;
    const float topBarY = inSimSelfResizable ? 6.0f : 4.0f;
    const float topBarH = 20.0f;

    ImGui::PushID(cfg.idPrefix);

    // ------------------------------------------------------------------------
    // ROW 1: Half-height dedicated full-width drag bar with [X] & [Pop Out]
    // ------------------------------------------------------------------------
    if (showDragBar) {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float closeW = 22.0f;
        const float popW = cfg.showPopOut ? 64.0f : 0.0f;

        // Close [X] button (far left)
        ImGui::SetCursorPos(ImVec2(padX, topBarY));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.45f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.24f, 0.24f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 1.0f));
        if (ImGui::ButtonLink("X##ChromeClose", ImVec2(closeW, topBarH - 2.0f))) {
            wnd.SetVisible(false);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::TimedTooltip::TextMD("Close window.");

        // Pop-Out button (far right)
        if (cfg.showPopOut) {
            ImGui::SetCursorPos(ImVec2(std::max(padX + closeW + 24.0f, winW - padX - popW), topBarY));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.45f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.52f, 0.78f, 0.85f));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 1.0f));
            if (ImGui::ButtonLink("Pop Out##ChromePop", ImVec2(popW, topBarH - 2.0f))) {
                state.pendingPositionMode = xplm_WindowPopOut;
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
            ImGui::TimedTooltip::TextMD("Pop out into a separate OS desktop window.");
        }

        // Unobstructed full-width drag zone between [X] and [Pop Out]
        const int dragL = static_cast<int>(padX + closeW + 6.0f);
        const int dragR = static_cast<int>(std::max(static_cast<float>(dragL + 24),
                                                    winW - padX - (cfg.showPopOut ? (popW + 6.0f) : 0.0f)));
        const int dragT = static_cast<int>(topBarY);
        const int dragB = static_cast<int>(topBarY + topBarH);
        wnd.SetWindowDragArea(dragL, dragT, dragR, dragB);

        const ImVec2 stripMin(winPos.x + static_cast<float>(dragL), winPos.y + static_cast<float>(dragT));
        const ImVec2 stripMax(winPos.x + static_cast<float>(dragR), winPos.y + static_cast<float>(dragB));
        const bool dragHovered = ImGui::IsMouseHoveringRect(stripMin, stripMax) && !wnd.IsWindowMoving();
        const bool dragActive = wnd.IsWindowMoving();

        // Subtle drag bar track + centered grip pill
        dl->AddRectFilled(
            ImVec2(stripMin.x, stripMin.y + 1.0f),
            ImVec2(stripMax.x, stripMax.y - 1.0f),
            (dragHovered || dragActive) ? IM_COL32(255, 255, 255, 28) : IM_COL32(255, 255, 255, 10),
            3.0f);
        const float midX = 0.5f * (stripMin.x + stripMax.x);
        const float midY = 0.5f * (stripMin.y + stripMax.y);
        const float pillHalfW = std::min(36.0f, 0.35f * (stripMax.x - stripMin.x));
        dl->AddRectFilled(
            ImVec2(midX - pillHalfW, midY - 2.0f),
            ImVec2(midX + pillHalfW, midY + 2.0f),
            (dragHovered || dragActive) ? IM_COL32(255, 255, 255, 185) : IM_COL32(255, 255, 255, 95),
            2.0f);

        if (dragHovered || dragActive) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        ImGui::TimedTooltip::TextMDProxy(
            ImGui::GetID("##ChromeDragBar"),
            dragHovered,
            "**Window Drag Bar**\n\nLeft-drag anywhere along this top strip to move, or **right-drag anywhere** inside the window.");
    } else {
        wnd.ClearWindowDragArea();
    }

    // Start inset inner region cleanly below Row 1 so content never fights resize borders
    const float bodyStartY = showDragBar ? (topBarY + topBarH + 4.0f) : 6.0f;
    ImGui::SetCursorPos(ImVec2(padX, bodyStartY));
    const ImVec2 innerSize(
        std::max(120.0f, winW - padX * 2.0f),
        std::max(80.0f, winH - bodyStartY - padBot));

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    const bool open = ImGui::BeginChild("##ChromeInnerBody", innerSize, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();

    if (open) {
        // --------------------------------------------------------------------
        // ROW 2: Bold Title (left) + optional right-side status / Dock button
        // --------------------------------------------------------------------
        ImFont* titleFont = flywithlua::GetFontByName("Roboto-Bold-20");
        if (!titleFont) titleFont = flywithlua::GetFontByName("Roboto-Medium-20");
        if (titleFont) ImGui::PushFont(titleFont);
        ImGui::TextUnformatted(cfg.title ? cfg.title : "");
        if (titleFont) ImGui::PopFont();

        if (drawRow2Right) {
            ImGui::SameLine();
            drawRow2Right();
        }
        if (cfg.showPopOut && wnd.IsPoppedOut()) {
            const float dockW = 92.0f;
            float rx = ImGui::GetWindowContentRegionMax().x - dockW;
            if (rx > ImGui::GetCursorPosX() + 8.0f) {
                ImGui::SameLine(rx);
            } else {
                ImGui::SameLine();
            }
            if (ImGui::SmallButtonLink("Dock in Sim##ChromeDock")) {
                state.pendingPositionMode = xplm_WindowPositionFree;
            }
            ImGui::TimedTooltip::TextMD("Return this window inside the X-Plane viewport.");
        }

        // --------------------------------------------------------------------
        // ROW 3: Subtitle (left) + Glass HUD & Opacity slider (right)
        // --------------------------------------------------------------------
        const bool hasSubtitle = (cfg.subtitle && cfg.subtitle[0] != '\0');
        const bool showGlassControls = cfg.showGlass && wnd.IsSelfDecorated() && !wnd.IsPoppedOut();
        if (hasSubtitle || showGlassControls) {
            ImGui::AlignTextToFramePadding();
            if (hasSubtitle) {
                ImFont* subFont = flywithlua::GetFontByName("Roboto-Regular-13");
                if (subFont) ImGui::PushFont(subFont);
                ImGui::TextDisabled("%s", cfg.subtitle);
                if (subFont) ImGui::PopFont();
            }
            if (showGlassControls) {
                const float glassBlockW = state.transparentHud ? 150.0f : 68.0f;
                float rx = ImGui::GetWindowContentRegionMax().x - glassBlockW;
                if (hasSubtitle) {
                    if (rx > ImGui::GetCursorPosX() + 10.0f) {
                        ImGui::SameLine(rx);
                    } else {
                        ImGui::SameLine();
                    }
                } else if (rx > 0.0f) {
                    ImGui::SetCursorPosX(rx);
                }
                ImGui::CheckboxLink("Glass##ChromeGlass", &state.transparentHud);
                ImGui::TimedTooltip::TextMD("**Glass HUD Mode**\n\nToggle translucent cockpit HUD overlay.");
                if (state.transparentHud) {
                    ImGui::SameLine();
                    int pct = static_cast<int>(std::lround(state.hudOpacity * 100.0f));
                    ImGui::SetNextItemWidth(74.0f);
                    if (ImGui::MouseWheelSlider("##ChromeOpacity", &pct, 25, 95, "%d%%", 0, 5.0f)) {
                        state.hudOpacity = static_cast<float>(pct) / 100.0f;
                    }
                    ImGui::TimedTooltip::TextMD("**Glass Opacity (`25%-95%`)**\n\nDrag or roll mouse wheel to adjust HUD translucency.");
                }
            }
        }

        ImGui::Separator();
    }

    return open;
}

inline void EndWindowChromeBody() {
    ImGui::EndChild();
    ImGui::PopID();
}

} // namespace flywithlua

#endif // FWL_WINDOW_CHROME_H_
