#ifndef FWL_WINDOW_CHROME_H_
#define FWL_WINDOW_CHROME_H_

#include "FlyWithLua.h"
#include "FlyWithLuaImGui.h"
#include "FWLSkunkCrafts.h"
#include "ImgWindow.h"
#include "contrib/imgee.h"

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>

namespace flywithlua {

struct FWLWindowChromeState {
    bool transparentHud = false;
    float hudOpacity = 0.72f;
    float contentZoom = 1.0f;
    float priorNonDefaultZoom = 1.25f;
    bool hasPriorZoom = false;
    int pendingPositionMode = -1;
    int savedSimL = 0;
    int savedSimT = 0;
    int savedSimR = 0;
    int savedSimB = 0;
    bool hasSavedSimGeom = false;

    // Debounced persistence tracking for geometry & chrome prefs
    int lastPersistedL = 0;
    int lastPersistedT = 0;
    int lastPersistedR = 0;
    int lastPersistedB = 0;
    double lastGeomChangeTime = -100.0;
    bool geomSavePending = false;
    bool prefsLoaded = false;
};

struct FWLWindowChromeConfig {
    const char* idPrefix = "FWL";
    const char* title = "FlyWithLua";
    const char* subtitle = "";
    bool showPopOut = true;
    bool showGlass = true;
    bool showZoom = true;
};

namespace ChromeDetail {

inline std::string TrimStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

inline std::string ReadPrefFromIni(const std::string& key) {
    std::ifstream ifs("./Resources/plugins/FlyWithLua/fwl_prefs.ini", std::ios::in);
    if (!ifs) return "";
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = TrimStr(line);
        if (t.empty() || t[0] == ';' || t[0] == '#') continue;
        size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        if (TrimStr(t.substr(0, eq)) == key) {
            return TrimStr(t.substr(eq + 1));
        }
    }
    return "";
}

inline WindowGeometry ClampRectToMainMonitor(int l, int t, int r, int b, int minW, int minH) {
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    int w = std::max(minW, r - l);
    int h = std::max(minH, t - b);
    int maxW = std::max(minW, (scrR - scrL) - 40);
    int maxH = std::max(minH, (scrT - scrB) - 60);
    if (w > maxW) w = maxW;
    if (h > maxH) h = maxH;
    if (l < scrL + 10) l = scrL + 10;
    if (l + w > scrR - 10) l = std::max(scrL + 10, scrR - 10 - w);
    if (t > scrT - 30) t = scrT - 30;
    if (t - h < scrB + 10) t = std::min(scrT - 30, scrB + 10 + h);
    return WindowGeometry(l, t, l + w, t - h);
}

} // namespace ChromeDetail

// Load persisted window geometry if present in fwl_prefs.ini, else return fallback.
inline WindowGeometry LoadPersistedWindowGeometry(
    const char* idPrefix,
    const WindowGeometry& fallback,
    int minW,
    int minH)
{
    std::string val = ChromeDetail::ReadPrefFromIni(std::string(idPrefix) + "Rect");
    if (val.empty()) {
        return fallback;
    }
    int l = 0, t = 0, r = 0, b = 0;
    if (std::sscanf(val.c_str(), "%d,%d,%d,%d", &l, &t, &r, &b) == 4 && r > l + 100 && t > b + 100) {
        return ChromeDetail::ClampRectToMainMonitor(l, t, r, b, minW, minH);
    }
    return fallback;
}

// Load persisted Glass, Opacity, and Zoom preferences from fwl_prefs.ini.
inline void LoadWindowChromePrefs(const char* idPrefix, FWLWindowChromeState& state, ImgWindow& wnd) {
    if (state.prefsLoaded) return;
    state.prefsLoaded = true;
    const std::string pfx(idPrefix);

    std::string glassStr = ChromeDetail::ReadPrefFromIni(pfx + "Glass");
    if (!glassStr.empty()) {
        state.transparentHud = (std::atoi(glassStr.c_str()) != 0);
    }
    std::string opStr = ChromeDetail::ReadPrefFromIni(pfx + "Opacity");
    if (!opStr.empty()) {
        int pct = std::atoi(opStr.c_str());
        if (pct >= 25 && pct <= 95) {
            state.hudOpacity = static_cast<float>(pct) / 100.0f;
        }
    }
    std::string zoomStr = ChromeDetail::ReadPrefFromIni(pfx + "Zoom");
    if (!zoomStr.empty()) {
        int pct = std::atoi(zoomStr.c_str());
        if (pct >= 75 && pct <= 200) {
            state.contentZoom = static_cast<float>(pct) / 100.0f;
        }
    }
    wnd.GetWindowGeometry(state.lastPersistedL, state.lastPersistedT,
                          state.lastPersistedR, state.lastPersistedB);
}

inline void SaveWindowGeometryNow(const char* idPrefix, FWLWindowChromeState& state, ImgWindow& wnd) {
    if (!wnd.IsInsideSim()) return;
    int l = 0, t = 0, r = 0, b = 0;
    wnd.GetWindowGeometry(l, t, r, b);
    if (r <= l + 100 || t <= b + 100) return;
    state.lastPersistedL = l;
    state.lastPersistedT = t;
    state.lastPersistedR = r;
    state.lastPersistedB = b;
    state.geomSavePending = false;
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%d,%d,%d,%d", l, t, r, b);
    flywithlua::scu::UpdatePrefInIniFile(std::string(idPrefix) + "Rect", buf);
}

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
inline void ProcessPendingWindowChromeActions(const char* idPrefix, ImgWindow& wnd, FWLWindowChromeState& state) {
    if (state.pendingPositionMode >= 0) {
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

    // Debounced geometry persistence (saves 0.8s after user finishes dragging/resizing)
    if (wnd.IsInsideSim() && wnd.GetVisible() && !wnd.IsWindowMoving()) {
        int l = 0, t = 0, r = 0, b = 0;
        wnd.GetWindowGeometry(l, t, r, b);
        double now = static_cast<double>(XPLMGetElapsedTime());
        if (l != state.lastPersistedL || t != state.lastPersistedT ||
            r != state.lastPersistedR || b != state.lastPersistedB) {
            if (!state.geomSavePending) {
                state.geomSavePending = true;
                state.lastGeomChangeTime = now;
            } else if ((now - state.lastGeomChangeTime) >= 0.8) {
                SaveWindowGeometryNow(idPrefix, state, wnd);
            }
        }
    }
}

// Renders the 3-tier self-decorated chrome prototype:
//   Row 1 (~20px): [X] Close | Subtle full-width left-drag bar | [Pop Out]
//   Row 2:         Bold Title + inline status (left) | Zoom controls (right)
//   Row 3:         Subtitle (left) | Glass HUD toggle & Opacity slider (right)
inline bool BeginWindowChromeBody(
    ImgWindow& wnd,
    FWLWindowChromeState& state,
    const FWLWindowChromeConfig& cfg,
    const std::function<void()>& drawTitleSuffix = nullptr,
    const std::function<void()>& drawRow3BeforeGlass = nullptr,
    float row3BeforeGlassEstWidth = 0.0f)
{
    LoadWindowChromePrefs(cfg.idPrefix, state, wnd);

    const bool inSimSelfResizable =
        wnd.IsInsideSim() && (wnd.GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
    const bool showDragBar = wnd.IsSelfDecorated() && !wnd.IsPoppedOut() && !wnd.IsInVR();

    const float winW = ImGui::GetWindowWidth();
    const float winH = ImGui::GetWindowHeight();
    const float padX = inSimSelfResizable ? 12.0f : 8.0f;
    const float padBot = inSimSelfResizable ? 6.0f : 4.0f;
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
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.24f, 0.24f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 1.0f));
        if (ImGui::ButtonLink("X##ChromeClose", ImVec2(closeW, topBarH - 2.0f))) {
            SaveWindowGeometryNow(cfg.idPrefix, state, wnd);
            wnd.SetVisible(false);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::TimedTooltip::TextMD("Close window.");

        // Pop-Out button (far right)
        if (cfg.showPopOut) {
            ImGui::SetCursorPos(ImVec2(std::max(padX + closeW + 24.0f, winW - padX - popW), topBarY));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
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

        // Subtle drag bar track + centered grip pill (~50% softer baseline, brighter on hover/drag)
        dl->AddRectFilled(
            ImVec2(stripMin.x, stripMin.y + 1.0f),
            ImVec2(stripMax.x, stripMax.y - 1.0f),
            (dragHovered || dragActive) ? IM_COL32(255, 255, 255, 16) : IM_COL32(255, 255, 255, 5),
            3.0f);
        const float midX = 0.5f * (stripMin.x + stripMax.x);
        const float midY = 0.5f * (stripMin.y + stripMax.y);
        const float pillHalfW = std::min(36.0f, 0.35f * (stripMax.x - stripMin.x));
        dl->AddRectFilled(
            ImVec2(midX - pillHalfW, midY - 1.75f),
            ImVec2(midX + pillHalfW, midY + 1.75f),
            dragActive ? IM_COL32(255, 255, 255, 130)
                       : (dragHovered ? IM_COL32(255, 255, 255, 95) : IM_COL32(255, 255, 255, 45)),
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

    // Inset inner body cleanly below Row 1 so content never fights resize borders
    const float bodyStartY = showDragBar ? (topBarY + topBarH + 4.0f) : 6.0f;
    ImGui::SetCursorPos(ImVec2(padX, bodyStartY));
    const ImVec2 innerSize(
        std::max(120.0f, winW - padX * 2.0f),
        std::max(80.0f, winH - bodyStartY - padBot));

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    const bool open = ImGui::BeginChild("##ChromeInnerBody", innerSize, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();

    if (open) {
        ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");

        // --------------------------------------------------------------------
        // ROW 2: Bold Title + inline status (left) | Content Zoom (right)
        // --------------------------------------------------------------------
        ImFont* titleFont = flywithlua::GetFontByName("Roboto-Bold-20");
        if (!titleFont) titleFont = flywithlua::GetFontByName("Roboto-Medium-20");
        if (titleFont) ImGui::PushFont(titleFont);
        ImGui::TextUnformatted(cfg.title ? cfg.title : "");
        if (titleFont) ImGui::PopFont();

        if (drawTitleSuffix) {
            ImGui::SameLine(0.0f, 10.0f);
            drawTitleSuffix();
        }

        // Right-aligned Zoom suite + Dock button (when popped out)
        const bool showDock = (cfg.showPopOut && wnd.IsPoppedOut());
        if (cfg.showZoom || showDock) {
            if (smallFont) ImGui::PushFont(smallFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));

            const float btnSz = ImGui::GetFrameHeight();
            const float lblW = cfg.showZoom ? ImGui::CalcTextSize("Zoom:").x : 0.0f;
            const float sliderW = 78.0f;
            const float zoomBlockW = cfg.showZoom
                                         ? (lblW + 5.0f + btnSz + 3.0f + sliderW + 3.0f + btnSz + 3.0f + btnSz)
                                         : 0.0f;
            const float dockBlockW = showDock ? (ImGui::CalcTextSize("Dock in Sim").x + 12.0f) : 0.0f;
            const float totalRightW = zoomBlockW + dockBlockW + (cfg.showZoom && showDock ? 8.0f : 0.0f);
            float rx = ImGui::GetWindowContentRegionMax().x - totalRightW;
            if (rx > ImGui::GetCursorPosX() + 10.0f) {
                ImGui::SameLine(rx);
            } else {
                ImGui::SameLine();
            }

            if (cfg.showZoom) {
                int zoomPct = static_cast<int>(std::lround(state.contentZoom * 100.0f));
                int newZoomPct = zoomPct;

                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted("Zoom:");
                ImGui::SameLine(0.0f, 5.0f);

                ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
                if (ImGui::ButtonLink("-##ZoomDec", ImVec2(btnSz, btnSz))) {
                    newZoomPct = std::max(75, zoomPct - 5);
                }
                ImGui::PopItemFlag();
                ImGui::TimedTooltip::TextMD("Decrease content text size (click or hold to repeat).");

                ImGui::SameLine(0.0f, 3.0f);
                ImGui::SetNextItemWidth(sliderW);
                ImGui::MouseWheelSlider("##ChromeZoom", &newZoomPct, 75, 200, "%d%%", 0, 5.0f);
                ImGui::TimedTooltip::TextMD("**Content Zoom (`75%%-200%%`)**\n\nScales the inner content area while keeping window chrome crisp at `100%%`. Saved automatically.");

                ImGui::SameLine(0.0f, 3.0f);
                ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
                if (ImGui::ButtonLink("+##ZoomInc", ImVec2(btnSz, btnSz))) {
                    newZoomPct = std::min(200, zoomPct + 5);
                }
                ImGui::PopItemFlag();
                ImGui::TimedTooltip::TextMD("Increase content text size (click or hold to repeat).");

                ImGui::SameLine(0.0f, 3.0f);
                const bool zoomModified = (zoomPct != 100);
                const bool isRestoreMode = (!zoomModified && state.hasPriorZoom);
                if (ImGui::ResetButton("##ZoomRst", zoomModified || isRestoreMode, btnSz, false, nullptr, isRestoreMode)) {
                    if (zoomModified) {
                        state.priorNonDefaultZoom = state.contentZoom;
                        state.hasPriorZoom = true;
                        newZoomPct = 100;
                    } else if (state.hasPriorZoom) {
                        newZoomPct = static_cast<int>(std::lround(state.priorNonDefaultZoom * 100.0f));
                    }
                }
                ImGui::TimedTooltip::TextMD(
                    isRestoreMode
                        ? "**Restore Previous Zoom**\n\nReturn to your previous custom zoom level."
                        : "**Reset Zoom to `100%%`**\n\nClick once to reset to `100%%`; click again to restore your previous zoom.");

                if (newZoomPct != zoomPct) {
                    if (newZoomPct != 100) {
                        state.priorNonDefaultZoom = static_cast<float>(newZoomPct) / 100.0f;
                        state.hasPriorZoom = true;
                    }
                    state.contentZoom = static_cast<float>(newZoomPct) / 100.0f;
                    flywithlua::scu::UpdatePrefInIniFile(
                        std::string(cfg.idPrefix) + "Zoom", std::to_string(newZoomPct));
                }
            }

            if (showDock) {
                if (cfg.showZoom) ImGui::SameLine(0.0f, 8.0f);
                if (ImGui::ButtonLink("Dock in Sim##ChromeDock")) {
                    state.pendingPositionMode = xplm_WindowPositionFree;
                }
                ImGui::TimedTooltip::TextMD("Return this window inside the X-Plane viewport.");
            }

            ImGui::PopStyleVar();
            if (smallFont) ImGui::PopFont();
        }

        // --------------------------------------------------------------------
        // ROW 3: Subtitle (left) | Optional high-level toggle + Glass HUD (right)
        // --------------------------------------------------------------------
        const bool hasSubtitle = (cfg.subtitle && cfg.subtitle[0] != '\0');
        const bool showGlassControls = cfg.showGlass && wnd.IsSelfDecorated() && !wnd.IsPoppedOut();
        const bool hasRow3Prefix = static_cast<bool>(drawRow3BeforeGlass);
        if (hasSubtitle || hasRow3Prefix || showGlassControls) {
            if (smallFont) ImGui::PushFont(smallFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));

            ImGui::AlignTextToFramePadding();
            if (hasSubtitle) {
                ImGui::TextDisabled("%s", cfg.subtitle);
            }
            if (hasRow3Prefix || showGlassControls) {
                const float glassLabelW = ImGui::CalcTextSize("Glass").x + ImGui::GetFrameHeight() + 6.0f;
                const float glassBlockW = showGlassControls
                                              ? (glassLabelW + (state.transparentHud ? (6.0f + 74.0f) : 0.0f))
                                              : 0.0f;
                const float prefixBlockW = hasRow3Prefix ? row3BeforeGlassEstWidth : 0.0f;
                const float gapW = (hasRow3Prefix && showGlassControls) ? 12.0f : 0.0f;
                const float totalR3W = prefixBlockW + gapW + glassBlockW;

                float rx = ImGui::GetWindowContentRegionMax().x - totalR3W;
                if (hasSubtitle) {
                    if (rx > ImGui::GetCursorPosX() + 10.0f) {
                        ImGui::SameLine(rx);
                    } else {
                        ImGui::SameLine();
                    }
                } else if (rx > 0.0f) {
                    ImGui::SetCursorPosX(rx);
                }

                if (hasRow3Prefix) {
                    drawRow3BeforeGlass();
                    if (showGlassControls) {
                        ImGui::SameLine(0.0f, gapW);
                    }
                }

                if (showGlassControls) {
                    if (ImGui::CheckboxLink("Glass##ChromeGlass", &state.transparentHud)) {
                        flywithlua::scu::UpdatePrefInIniFile(
                            std::string(cfg.idPrefix) + "Glass", state.transparentHud ? "1" : "0");
                    }
                    ImGui::TimedTooltip::TextMD("**Glass HUD Mode**\n\nToggle translucent cockpit HUD overlay. Saved automatically.");
                    if (state.transparentHud) {
                        ImGui::SameLine(0.0f, 6.0f);
                        int pct = static_cast<int>(std::lround(state.hudOpacity * 100.0f));
                        int newPct = pct;
                        ImGui::SetNextItemWidth(74.0f);
                        if (ImGui::MouseWheelSlider("##ChromeOpacity", &newPct, 25, 95, "%d%%", 0, 5.0f)) {
                            state.hudOpacity = static_cast<float>(newPct) / 100.0f;
                            flywithlua::scu::UpdatePrefInIniFile(
                                std::string(cfg.idPrefix) + "Opacity", std::to_string(newPct));
                        }
                        ImGui::TimedTooltip::TextMD("**Glass Opacity (`25%%-95%%`)**\n\nDrag or roll mouse wheel to adjust HUD translucency. Saved automatically.");
                    }
                }
            }

            ImGui::PopStyleVar();
            if (smallFont) ImGui::PopFont();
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
