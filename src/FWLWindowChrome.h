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
    float hudOpacity = 0.85f;
    float contentZoom = 1.0f;
    float committedWindowZoom = 1.0f;
    float priorNonDefaultZoom = 1.25f;
    bool hasPriorZoom = false;
    double lastZoomStepTime = -10.0;
    double zoomDebounceUntil = -1.0;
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
    std::string lastTitle;
};

struct FWLWindowChromeConfig {
    const char* idPrefix = "FWL";
    const char* title = "FlyWithLua";
    const char* subtitle = "";
    bool showPopOut = true;
    bool showGlass = true;
    bool showZoom = true;
    bool scaleWindowOnZoom = true;
    // Canonical Bar-Title layout (ON by default): render the window title in crisp monospace inside
    // the top drag bar instead of a grip pill (and omit the duplicate 20pt title row).
    bool compactTitleInDragBar = true;
    // When compactTitleInDragBar is true and status/action callbacks exist (e.g. Dev Console),
    // true puts status/actions inline between Zoom and Glass on a single Row 2; false gives them
    // their own dedicated Row 2 above the Zoom/Glass bar.
    bool compactInlineStatus = false;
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
    state.committedWindowZoom = state.contentZoom;
    wnd.SetCurrentZoomScale(state.contentZoom);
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

// Filter text input with crisp visible border and smaller italic placeholder text when empty
// (typed text renders in the caller's active regular font at full size).
inline bool DrawFilterInputWithHint(
    const char* id,
    const char* hint,
    char* buf,
    size_t bufSize,
    float width,
    ImGuiInputTextFlags flags = 0,
    ImGuiInputTextCallback callback = nullptr,
    void* userData = nullptr,
    ImFont* hintFont = nullptr,
    float hintFontSize = 0.0f)
{
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.62f, 0.68f, 0.78f, 0.85f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.15f, 0.18f, 0.23f, 0.92f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.20f, 0.24f, 0.30f, 0.96f));
    ImGui::SetNextItemWidth(width);
    const bool result = ImGui::InputText(id, buf, bufSize, flags, callback, userData);
    const ImVec2 rMin = ImGui::GetItemRectMin();
    const ImVec2 rMax = ImGui::GetItemRectMax();
    ImGui::PopStyleColor(3);

    if (buf && buf[0] == '\0' && hint && hint[0] != '\0') {
        const float activeFontSz = ImGui::GetFontSize();
        ImFont* hf = hintFont;
        if (hf) ImGui::PushFont(hf);
        const float hfSize = (hintFontSize > 0.0f)
            ? hintFontSize
            : ((activeFontSz > 0.0f) ? activeFontSz : ImGui::GetFontSize());
        const ImGuiStyle& st = ImGui::GetStyle();
        const ImVec2 clipMin(rMin.x + st.FramePadding.x, rMin.y + 1.0f);
        const ImVec2 clipMax(rMax.x - st.FramePadding.x, rMax.y - 1.0f);
        const float textY = std::floor(0.5f * (rMin.y + rMax.y - hfSize) + 0.5f);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PushClipRect(clipMin, clipMax, true);
        dl->AddText(ImGui::GetFont(), hfSize, ImVec2(clipMin.x, textY), IM_COL32(168, 179, 198, 178), hint);
        dl->PopClipRect();
        if (hf) ImGui::PopFont();
    }
    return result;
}

// Sleek vector clear-filter button (pixel-snapped circular badge with ImGee's crisp "cross"
// vector icon, Hand cursor when active, and TimedTooltip even when idle/inactive).
inline bool DrawClearFilterButton(
    const char* id,
    bool active,
    float width,
    float height,
    const char* activeTooltipMD,
    const char* idleTooltipMD)
{
    bool clicked = false;
    ImVec2 pMin, pMax;
    bool hovered = false;

    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.27f, 0.33f, 0.78f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.68f, 0.24f, 0.24f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.54f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.62f, 0.68f, 0.78f, 0.85f));
        clicked = ImGui::ButtonLink(id, ImVec2(width, height));
        pMin = ImGui::GetItemRectMin();
        pMax = ImGui::GetItemRectMax();
        hovered = ImGui::IsItemHovered();
        ImGui::PopStyleColor(4);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.18f, 0.22f, 0.48f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.18f, 0.22f, 0.48f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.16f, 0.18f, 0.22f, 0.48f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.50f, 0.56f, 0.66f, 0.58f));
        ImGui::Button(id, ImVec2(width, height));
        pMin = ImGui::GetItemRectMin();
        pMax = ImGui::GetItemRectMax();
        hovered = ImGui::IsItemHovered();
        ImGui::PopStyleColor(4);
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Snap center to exact pixel center (.5) so circle and ImGee cross align symmetrically
    const float cx = std::floor(0.5f * (pMin.x + pMax.x)) + 0.5f;
    const float cy = std::floor(0.5f * (pMin.y + pMax.y)) + 0.5f;
    const float minDim = std::min(pMax.x - pMin.x, pMax.y - pMin.y);
    const float r = std::max(5.0f, std::floor(minDim * 0.34f));
    const float iconSz = std::round(r * 1.75f);
    const ImVec2 iconPos(cx - iconSz * 0.5f, cy - iconSz * 0.5f);

    if (active) {
        const ImU32 circleCol = hovered ? IM_COL32(255, 255, 255, 52) : IM_COL32(255, 255, 255, 30);
        const ImU32 crossCol = hovered ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 236, 244, 240);
        dl->AddCircleFilled(ImVec2(cx, cy), r, circleCol, 28);
        ImGui::DrawVectorIcon(dl, iconPos, iconSz, crossCol, "cross");
    } else {
        const ImU32 ghostCircle = IM_COL32(180, 190, 206, 62);
        const ImU32 ghostCross = IM_COL32(168, 178, 194, 118);
        dl->AddCircle(ImVec2(cx, cy), r, ghostCircle, 28, 1.0f);
        ImGui::DrawVectorIcon(dl, iconPos, iconSz, ghostCross, "cross");
    }

    const char* tip = active ? activeTooltipMD : (idleTooltipMD ? idleTooltipMD : activeTooltipMD);
    if (tip && tip[0] != '\0') {
        ImGui::TimedTooltip::TextMDProxy(ImGui::GetID(id), hovered, "%s", tip);
    }
    return clicked;
}

// Draw crisp vector X-Plane-style Pop-Out (overlapping window) / Pop-In (dock back) glyph
inline void DrawPopOutGlyph(ImDrawList* dl, const ImVec2& pMin, const ImVec2& pMax, ImU32 col, bool isPoppedOut) {
    const float cx = 0.5f * (pMin.x + pMax.x);
    const float cy = 0.5f * (pMin.y + pMax.y);
    const float s = std::min(pMax.x - pMin.x, pMax.y - pMin.y) * 0.34f;
    if (!isPoppedOut) {
        // Two overlapping window rectangles (classic X-Plane pop-out icon)
        dl->AddRect(ImVec2(cx - s * 1.05f, cy - s * 0.45f), ImVec2(cx + s * 0.45f, cy + s * 1.05f), col, 1.0f, 1.25f, ImDrawFlags_None);
        dl->AddRectFilled(ImVec2(cx - s * 0.35f, cy - s * 1.05f), ImVec2(cx + s * 1.15f, cy + s * 0.45f), IM_COL32(34, 37, 43, 220), 1.0f);
        dl->AddRect(ImVec2(cx - s * 0.35f, cy - s * 1.05f), ImVec2(cx + s * 1.15f, cy + s * 0.45f), col, 1.0f, 1.25f, ImDrawFlags_None);
        dl->AddLine(ImVec2(cx - s * 0.35f, cy - s * 0.65f), ImVec2(cx + s * 1.15f, cy - s * 0.65f), col, 1.25f);
    } else {
        // Dock-in: box with inward bottom-left arrow
        dl->AddRect(ImVec2(cx - s * 1.05f, cy - s * 1.05f), ImVec2(cx + s * 1.05f, cy + s * 1.05f), col, 1.0f, 1.25f, ImDrawFlags_None);
        dl->AddLine(ImVec2(cx + s * 0.65f, cy - s * 0.65f), ImVec2(cx - s * 0.45f, cy + s * 0.45f), col, 1.4f);
        dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx + s * 0.20f, cy + s * 0.45f), col, 1.4f);
        dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx - s * 0.45f, cy - s * 0.20f), col, 1.4f);
    }
}

// Permanently disable Dear ImGui's imgui.ini persistence for our context so all state
// lives exclusively in FlyWithLua's own fwl_prefs.ini (call right after ImgWindow construction
// before Frame 0 NewFrame() runs, as well as in beforeBegin()).
inline void DisableImGuiIniPersistence() {
    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui::GetIO().IniFilename = nullptr;
    }
}

// Call from ImgWindow::beforeBegin()
inline ImGuiWindowFlags_ ApplyWindowChromeStyle(ImgWindow& wnd, const FWLWindowChromeState& state) {
    DisableImGuiIniPersistence();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 5.0f;
    st.WindowBorderSize = 1.0f;
    st.FrameBorderSize = 1.0f;
    st.Colors[ImGuiCol_Border] = ImVec4(0.46f, 0.50f, 0.58f, 0.65f);
    st.Colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.20f, 0.25f, 0.85f);
    st.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.24f, 0.27f, 0.33f, 0.92f);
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
    // Fixed 1-page-app outer chrome: NEVER allow outer scrollbars, wheel scroll, or imgui.ini saves
    return static_cast<ImGuiWindowFlags_>(
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse |
        ImGuiWindowFlags_NoSavedSettings);
}

// Call from OnFlightLoopTick() outside ImGui draw callbacks.
// Returns true if the window just switched into xplm_WindowPopOut (so the subclass can
// re-apply its OS titlebar via SetWindowTitle()).
inline bool ProcessPendingWindowChromeActions(const char* idPrefix, ImgWindow& wnd, FWLWindowChromeState& state) {
    bool poppedOutNow = false;
    if (state.pendingPositionMode >= 0) {
        const XPLMWindowPositioningMode targetMode =
            static_cast<XPLMWindowPositioningMode>(state.pendingPositionMode);
        state.pendingPositionMode = -1;

        if (targetMode == xplm_WindowPopOut && wnd.IsInsideSim()) {
            wnd.GetWindowGeometry(state.savedSimL, state.savedSimT, state.savedSimR, state.savedSimB);
            state.hasSavedSimGeom = (state.savedSimR > state.savedSimL && state.savedSimT > state.savedSimB);
        }

        wnd.SetWindowPositioningMode(targetMode);

        if (targetMode == xplm_WindowPopOut) {
            poppedOutNow = true;
        }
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
    return poppedOutNow;
}

// Renders the 3-tier self-decorated chrome prototype:
//   Row 1 (~18px): [X] Close | Perfectly aligned full-width drag bar | [Pop-Out icon]
//   Row 2:         Bold Title + inline status (left) | Zoom controls (right)
//   Row 3:         Subtitle + optional "| toggle" (left) | Glass HUD & Opacity (right)
inline bool BeginWindowChromeBody(
    ImgWindow& wnd,
    FWLWindowChromeState& state,
    const FWLWindowChromeConfig& cfg,
    const std::function<void()>& drawTitleSuffix = nullptr,
    const std::function<void()>& drawRow3AfterSubtitle = nullptr)
{
    LoadWindowChromePrefs(cfg.idPrefix, state, wnd);
    if (cfg.title && cfg.title[0] != '\0') {
        state.lastTitle = cfg.title;
    }

    const bool inVR = wnd.IsInVR();
    const bool inSimSelfResizable =
        wnd.IsInsideSim() && (wnd.GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
    // Self-decorated windows get no native titlebar or [X] in VR either -- render Row 1 in VR too!
    const bool showDragBar = wnd.IsSelfDecorated() && !wnd.IsPoppedOut();
    const bool showPopBtn = cfg.showPopOut && !inVR;

    const float winW = ImGui::GetWindowWidth();
    const float winH = ImGui::GetWindowHeight();
    const float padX = inSimSelfResizable ? 16.0f : 8.0f;
    // Account for X-Plane's ~15-boxel self-resize hit zone along left/right/bottom edges
    // so bottom footer buttons (e.g. Macros Browser "Dev Console" / "Reload Scripts" and
    // Dev Console "Run") are never stolen by X-Plane's drag-resize handler.
    const float outerPadY = ImGui::GetStyle().WindowPadding.y;
    const float padBot = std::max(inSimSelfResizable ? 18.0f : 6.0f, outerPadY + 2.0f);
    const float topBarY = inSimSelfResizable ? 6.0f : 4.0f;
    const float barItemH = 18.0f;

    ImGui::PushID(cfg.idPrefix);

    // ------------------------------------------------------------------------
    // ROW 1: Half-height dedicated full-width drag bar with [X] & Pop-Out icon
    // ------------------------------------------------------------------------
    if (showDragBar) {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float closeW = 22.0f;
        const float popW = showPopBtn ? 22.0f : 0.0f;

        // Close [X] button (far left)
        ImGui::SetCursorPos(ImVec2(padX, topBarY));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.24f, 0.24f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 1.0f));
        if (ImGui::ButtonLink("X##ChromeClose", ImVec2(closeW, barItemH))) {
            SaveWindowGeometryNow(cfg.idPrefix, state, wnd);
            wnd.SetVisible(false);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::TimedTooltip::TextMD("Close window.");

        // Pop-Out icon button (far right, symmetrical 22x18 with [X]; 2D in-sim only)
        if (showPopBtn) {
            ImGui::SetCursorPos(ImVec2(std::max(padX + closeW + 24.0f, winW - padX - popW), topBarY));
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.30f, 0.52f, 0.78f, 0.85f));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##ChromePop", ImVec2(popW, barItemH))) {
                state.pendingPositionMode = xplm_WindowPopOut;
            }
            const ImVec2 btnMin = ImGui::GetItemRectMin();
            const ImVec2 btnMax = ImGui::GetItemRectMax();
            const bool popHov = ImGui::IsItemHovered();
            DrawPopOutGlyph(dl, btnMin, btnMax,
                            popHov ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 225, 232, 220),
                            false);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
            ImGui::TimedTooltip::TextMD("**Pop Out Window**\n\nDetach into a separate OS desktop window.");
        }

        // Unobstructed full-width title/drag zone between [X] and [Pop Out] (2D drag only; VR uses native 3D handle)
        const int dragL = static_cast<int>(padX + closeW + 6.0f);
        const int dragR = static_cast<int>(std::max(static_cast<float>(dragL + 24),
                                                    winW - padX - (showPopBtn ? (popW + 6.0f) : 0.0f)));
        const int dragT = static_cast<int>(topBarY);
        const int dragB = static_cast<int>(topBarY + barItemH);
        if (!inVR) {
            wnd.SetWindowDragArea(dragL, dragT, dragR, dragB);
        } else {
            wnd.ClearWindowDragArea();
        }

        const ImVec2 stripMin(winPos.x + static_cast<float>(dragL), winPos.y + topBarY);
        const ImVec2 stripMax(winPos.x + static_cast<float>(dragR), winPos.y + topBarY + barItemH);
        const bool dragHovered = !inVR && ImGui::IsMouseHoveringRect(stripMin, stripMax) && !wnd.IsWindowMoving();
        const bool dragActive = !inVR && wnd.IsWindowMoving();

        // Subtle drag bar track + centered monospace title (experimental) or grip pill aligned flush with [X] and Pop-Out icon
        dl->AddRectFilled(
            stripMin,
            stripMax,
            (dragHovered || dragActive) ? IM_COL32(255, 255, 255, 16) : IM_COL32(255, 255, 255, 5),
            3.0f);
        const float midX = 0.5f * (stripMin.x + stripMax.x);
        const float midY = 0.5f * (stripMin.y + stripMax.y);
        if (cfg.compactTitleInDragBar && cfg.title && cfg.title[0] != '\0') {
            ImFont* monoBarFont = flywithlua::GetFontByName("RobotoMono-Regular-13");
            if (!monoBarFont) monoBarFont = ImGui::GetDefaultFont();
            if (!monoBarFont) monoBarFont = ImGui::GetFont();
            const float fSz = monoBarFont ? monoBarFont->LegacySize : ImGui::GetFontSize();
            const ImVec2 tSz = monoBarFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, cfg.title);
            const float tx = std::max(stripMin.x + 8.0f, midX - 0.5f * tSz.x);
            const float ty = midY - 0.5f * tSz.y;
            const ImVec4 textCol4 = ImGui::GetStyleColorVec4(ImGuiCol_Text);
            const ImU32 tCol = ImGui::GetColorU32(ImVec4(
                textCol4.x, textCol4.y, textCol4.z,
                dragActive ? 0.96f : (dragHovered ? 0.92f : 0.78f)));
            dl->PushClipRect(stripMin, stripMax, true);
            dl->AddText(monoBarFont, fSz, ImVec2(tx, ty), tCol, cfg.title);
            dl->PopClipRect();
        } else {
            const float pillHalfW = std::min(36.0f, 0.35f * (stripMax.x - stripMin.x));
            dl->AddRectFilled(
                ImVec2(midX - pillHalfW, midY - 1.75f),
                ImVec2(midX + pillHalfW, midY + 1.75f),
                dragActive ? IM_COL32(255, 255, 255, 130)
                           : (dragHovered ? IM_COL32(255, 255, 255, 95) : IM_COL32(255, 255, 255, 45)),
                2.0f);
        }

        if (dragHovered || dragActive) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        ImGui::TimedTooltip::TextMDProxy(
            ImGui::GetID("##ChromeDragBar"),
            dragHovered,
            "**Window Drag Bar**\n\n"
            "Left-drag anywhere along this top bar to move the window.\n\n"
            "<icon info color=#1E64B4 /> **Tip:** You can also **right-drag anywhere** inside any FlyWithLua window to move it!");
    } else {
        wnd.ClearWindowDragArea();
    }

    // Inset inner body cleanly below Row 1 with 4px top headroom inside the
    // borderless child so Row 2 badges (e.g. LUA RUNNING) never clip at y=0
    // while keeping Row 2's visual vertical position unchanged.
    const float bodyStartY = showDragBar ? (topBarY + barItemH + 3.0f) : 2.0f;
    ImGui::SetCursorPos(ImVec2(padX, bodyStartY));
    const ImVec2 innerSize(
        std::max(120.0f, winW - padX * 2.0f),
        std::max(80.0f, winH - bodyStartY - padBot));

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    const bool open = ImGui::BeginChild("##ChromeInnerBody", innerSize, false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();

    if (open) {
        ImGui::SetCursorPosY(4.0f);
        ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");

        const bool hasSubtitle = (cfg.subtitle && cfg.subtitle[0] != '\0');
        const bool showGlassControls = cfg.showGlass && wnd.IsSelfDecorated() && !wnd.IsPoppedOut();
        const bool hasAfterSub = static_cast<bool>(drawRow3AfterSubtitle);
        const bool titleMovedToBar = (cfg.compactTitleInDragBar && cfg.title && cfg.title[0] != '\0');
        const bool hasHeaderStatus = static_cast<bool>(drawTitleSuffix) || hasAfterSub;
        bool glassDrawnInline = false;

        auto drawGlassBlock = [&]() {
            if (ImGui::CheckboxLink("Glass##ChromeGlass", &state.transparentHud)) {
                flywithlua::scu::UpdatePrefInIniFile(
                    std::string(cfg.idPrefix) + "Glass", state.transparentHud ? "1" : "0");
                // Whenever Glass transitions from OFF -> ON, clamp opacity into [85%, 95%] so
                // tinted-glass translucency is immediately subtle and visible (never too transparent
                // from a prior low setting, and never pegged at 100% opaque).
                if (state.transparentHud) {
                    const float clamped = std::clamp(state.hudOpacity, 0.85f, 0.95f);
                    if (std::fabs(clamped - state.hudOpacity) > 0.001f) {
                        state.hudOpacity = clamped;
                        const int pct = static_cast<int>(std::lround(clamped * 100.0f));
                        flywithlua::scu::UpdatePrefInIniFile(
                            std::string(cfg.idPrefix) + "Opacity", std::to_string(pct));
                    }
                }
            }
            ImGui::TimedTooltip::TextMD("**Glass HUD Mode**\n\nToggle translucent cockpit HUD overlay. Saved automatically.");
            if (state.transparentHud) {
                ImGui::SameLine(0.0f, 6.0f);
                int pct = static_cast<int>(std::lround(state.hudOpacity * 100.0f));
                int newPct = pct;
                ImGui::SetNextItemWidth(74.0f);
                if (ImGui::MouseWheelSlider("##ChromeOpacity", &newPct, 25, 95, "%d%%", 0, 2.0f)) {
                    state.hudOpacity = static_cast<float>(newPct) / 100.0f;
                    flywithlua::scu::UpdatePrefInIniFile(
                        std::string(cfg.idPrefix) + "Opacity", std::to_string(newPct));
                }
                ImGui::TimedTooltip::TextMD("**Glass Opacity (`25%%-95%%`)**\n\nDrag or roll mouse wheel to adjust HUD translucency. Saved automatically.");
            }
        };

        auto drawZoomBlock = [&]() {
            if (!cfg.showZoom) {
                return;
            }
            const float btnSz = ImGui::GetFrameHeight();
            const float sliderW = 78.0f;
            int zoomPct = static_cast<int>(std::lround(state.contentZoom * 100.0f));
            int newZoomPct = zoomPct;

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Zoom:");
            ImGui::SameLine(0.0f, 5.0f);

            // Throttle ImGui's default 20Hz ButtonRepeat down to ~50% (~10Hz / 0.10s cadence)
            // so holding '-' or '+' stays controllable and never rockets into the clamps.
            constexpr double kZoomRepeatMinIntervalSec = 0.095;
            const double nowSec = ImGui::GetTime();

            ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
            if (ImGui::ButtonLink("-##ZoomDec", ImVec2(btnSz, btnSz))) {
                if (ImGui::IsItemActivated() || (nowSec - state.lastZoomStepTime) >= kZoomRepeatMinIntervalSec) {
                    newZoomPct = std::max(75, zoomPct - 5);
                    state.lastZoomStepTime = nowSec;
                }
            }
            ImGui::PopItemFlag();
            ImGui::TimedTooltip::TextMD("Decrease content text size (click or hold to repeat).");

            ImGui::SameLine(0.0f, 3.0f);
            ImGui::SetNextItemWidth(sliderW);
            ImGui::MouseWheelSlider("##ChromeZoom", &newZoomPct, 75, 200, "%d%%", 0, 5.0f);
            const bool zoomSliderActive = ImGui::IsItemActive();
            ImGui::TimedTooltip::TextMD("**Content Zoom (`75%%-200%%`)**\n\nScales the inner content area (and resizes the window proportionally around it) while keeping chrome crisp at `100%%`. Saved automatically.");

            ImGui::SameLine(0.0f, 3.0f);
            ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
            if (ImGui::ButtonLink("+##ZoomInc", ImVec2(btnSz, btnSz))) {
                if (ImGui::IsItemActivated() || (nowSec - state.lastZoomStepTime) >= kZoomRepeatMinIntervalSec) {
                    newZoomPct = std::min(200, zoomPct + 5);
                    state.lastZoomStepTime = nowSec;
                }
            }
            ImGui::PopItemFlag();
            ImGui::TimedTooltip::TextMD("Increase content text size (click or hold to repeat).");

            ImGui::SameLine(0.0f, 3.0f);
            const bool zoomModified = (zoomPct != 100);
            const bool isRestoreMode = (!zoomModified && state.hasPriorZoom);
            const bool resetClicked = ImGui::ResetButton("##ZoomRst", zoomModified || isRestoreMode, btnSz, false, nullptr, isRestoreMode);
            if (resetClicked) {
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
                const float newZoom = static_cast<float>(newZoomPct) / 100.0f;
                if (newZoomPct != 100) {
                    state.priorNonDefaultZoom = newZoom;
                    state.hasPriorZoom = true;
                }
                state.contentZoom = newZoom;
                wnd.SetCurrentZoomScale(newZoom);
                // Debounce wheel and [-]/[+] window-resize commits by 0.325s in both 2D and VR so rapid
                // ticks trigger a single snappy resize on pause; slider release and Reset commit immediately.
                state.zoomDebounceUntil = (zoomSliderActive || resetClicked) ? -1.0 : (ImGui::GetTime() + 0.325);
                flywithlua::scu::UpdatePrefInIniFile(
                    std::string(cfg.idPrefix) + "Zoom", std::to_string(newZoomPct));
            }

            // Defer proportional window resize until slider drag releases / Reset (0ms) or
            // 0.325s after the last wheel / stepper tick.
            const bool zoomDebouncing =
                (state.zoomDebounceUntil > 0.0) && (ImGui::GetTime() < state.zoomDebounceUntil);
            if (!zoomSliderActive && !zoomDebouncing && cfg.scaleWindowOnZoom &&
                std::fabs(state.contentZoom - state.committedWindowZoom) > 0.001f) {
                state.zoomDebounceUntil = -1.0;
                wnd.ScaleWindowGeometry(state.committedWindowZoom, state.contentZoom);
                state.committedWindowZoom = state.contentZoom;
            }
        };

        // --------------------------------------------------------------------
        // ROW 2: Classic Bold Title + status, OR Bar-Title 2-Row dedicated status row
        // --------------------------------------------------------------------
        if (!titleMovedToBar) {
            ImFont* titleFont = flywithlua::GetFontByName("Roboto-Bold-20");
            if (!titleFont) titleFont = flywithlua::GetFontByName("Roboto-Medium-20");
            if (titleFont) ImGui::PushFont(titleFont);
            ImGui::TextUnformatted(cfg.title ? cfg.title : "");
            if (titleFont) ImGui::PopFont();

            if (drawTitleSuffix) {
                ImGui::SameLine(0.0f, 10.0f);
                drawTitleSuffix();
            }

            // Place action toggles (e.g. Auto-open on error | Macros) or concise subtitle on Row 2
            // so Row 3 stays dedicated to the canonical Left-Zoom | Right-Glass control bar.
            if (hasAfterSub || hasSubtitle) {
                if (smallFont) ImGui::PushFont(smallFont);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
                ImGui::SameLine(0.0f, 12.0f);
                ImGui::AlignTextToFramePadding();
                if (hasAfterSub) {
                    drawRow3AfterSubtitle();
                } else if (hasSubtitle) {
                    ImGui::TextDisabled("%s", cfg.subtitle);
                }
                ImGui::PopStyleVar();
                if (smallFont) ImGui::PopFont();
            }
        } else if (hasHeaderStatus && !cfg.compactInlineStatus) {
            // Bar-Title 2-Row option: Row 2 holds status badge + action toggles cleanly above Zoom/Glass
            if (smallFont) ImGui::PushFont(smallFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
            bool drewLeft = false;
            if (drawTitleSuffix) {
                drawTitleSuffix();
                drewLeft = true;
            }
            if (hasAfterSub) {
                if (drewLeft) ImGui::SameLine(0.0f, 10.0f);
                ImGui::AlignTextToFramePadding();
                drawRow3AfterSubtitle();
            }
            ImGui::PopStyleVar();
            if (smallFont) ImGui::PopFont();
        }

        // --------------------------------------------------------------------
        // CONTROL BAR (Row 3 in Classic / Bar 2-Row, Row 2 in Bar 1-Row / Macros):
        //   LEFT:  Zoom: [-] [100%] [+] [Reset]  (0.0px drift under TopLeft anchor!)
        //   [Optional inline status/actions in Bar 1-Row mode]
        //   RIGHT: Glass [Opacity] (+ [Pop-In] when popped out)
        // --------------------------------------------------------------------
        const bool inlineStatusInControlBar = (titleMovedToBar && hasHeaderStatus && cfg.compactInlineStatus);
        const bool showDock = (cfg.showPopOut && wnd.IsPoppedOut());
        if (cfg.showZoom || inlineStatusInControlBar || showGlassControls || showDock) {
            if (smallFont) ImGui::PushFont(smallFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));

            const float btnSz = ImGui::GetFrameHeight();
            bool drewAnyLeft = false;
            if (cfg.showZoom) {
                drawZoomBlock();
                drewAnyLeft = true;
            }
            if (inlineStatusInControlBar) {
                if (drewAnyLeft) {
                    ImGui::SameLine(0.0f, 10.0f);
                    ImGui::TextDisabled("|");
                    ImGui::SameLine(0.0f, 10.0f);
                }
                if (drawTitleSuffix) {
                    drawTitleSuffix();
                    drewAnyLeft = true;
                }
                if (hasAfterSub) {
                    if (drawTitleSuffix) ImGui::SameLine(0.0f, 10.0f);
                    ImGui::AlignTextToFramePadding();
                    drawRow3AfterSubtitle();
                    drewAnyLeft = true;
                }
            }

            if (showGlassControls || showDock) {
                const float glassLabelW = ImGui::CalcTextSize("Glass").x + btnSz + 6.0f;
                const float glassBlockW = showGlassControls
                                              ? (glassLabelW + (state.transparentHud ? (6.0f + 74.0f) : 0.0f))
                                              : 0.0f;
                const float dockBlockW = showDock ? (btnSz + 4.0f) : 0.0f;
                const float totalRightW = glassBlockW + dockBlockW + ((showGlassControls && showDock) ? 6.0f : 0.0f);
                const float leftEndX = drewAnyLeft
                                           ? (ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x)
                                           : 0.0f;
                float rx = ImGui::GetWindowContentRegionMax().x - totalRightW;
                if (drewAnyLeft) {
                    if (rx > leftEndX + 10.0f) {
                        ImGui::SameLine(rx);
                    } else {
                        ImGui::SameLine(0.0f, 10.0f);
                    }
                } else if (rx > 0.0f) {
                    ImGui::SetCursorPosX(rx);
                }

                if (showGlassControls) {
                    drawGlassBlock();
                    glassDrawnInline = true;
                }
                if (showDock) {
                    if (showGlassControls) ImGui::SameLine(0.0f, 6.0f);
                    if (ImGui::ButtonLink("##ChromeDock", ImVec2(btnSz + 4.0f, btnSz))) {
                        state.pendingPositionMode = xplm_WindowPositionFree;
                    }
                    DrawPopOutGlyph(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                    ImGui::IsItemHovered() ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 225, 232, 220),
                                    true);
                    ImGui::TimedTooltip::TextMD("**Pop In / Dock Window**\n\nReturn this window inside the X-Plane viewport.");
                }
            }

            ImGui::PopStyleVar();
            if (smallFont) ImGui::PopFont();
        }
        (void)glassDrawnInline;

        ImGui::Separator();
    }

    return open;
}

inline void EndWindowChromeBody() {
    ImGui::EndChild();
    ImGui::PopID();
}

// Reusable VR Thumbstick / Wheel Focus Latch with Visual Forgiving Capture Halo.
// Once a VR user starts thumbsticking inside a narrow input box (e.g. Dev Console lua>
// prompt or Macros Browser search box), wheel input latches onto that input across a
// generous forgiving capture halo (+/-54px vertically, clamped to the window) for ~0.80s
// of idle time, consuming io.MouseWheel BEFORE sibling scrollable panels see it and
// drawing a subtle glowing capture zone so the pilot can see where they are locked in.
struct FWLVrWheelLatch {
    static constexpr float kDefaultDurationSec = 0.80f;
    static constexpr float kHaloPadX           = 16.0f;
    static constexpr float kHaloPadY           = 54.0f;

    bool   active        = false;
    float  timer         = 0.0f;
    float  capturedWheel = 0.0f;
    ImVec2 haloMin       = ImVec2(0.0f, 0.0f);
    ImVec2 haloMax       = ImVec2(0.0f, 0.0f);

    void Reset() {
        active        = false;
        timer         = 0.0f;
        capturedWheel = 0.0f;
    }

    // Call at the TOP of buildInterface() BEFORE any scrollable log/table child renders.
    void BeginFrame(bool inVR) {
        capturedWheel = 0.0f;
        if (!inVR || !active) {
            if (!inVR) {
                Reset();
            }
            return;
        }
        ImGuiIO& io = ImGui::GetIO();
        timer -= io.DeltaTime;
        const ImVec2 mp = ImGui::GetMousePos();
        const bool mouseValid = (mp.x > -FLT_MAX * 0.5f && mp.y > -FLT_MAX * 0.5f);
        const bool inHalo = mouseValid &&
                            (haloMax.x > haloMin.x && haloMax.y > haloMin.y) &&
                            (mp.x >= haloMin.x && mp.x <= haloMax.x &&
                             mp.y >= haloMin.y && mp.y <= haloMax.y);
        if (timer <= 0.0f || !inHalo || ImGui::IsAnyMouseDown()) {
            Reset();
            return;
        }
        if (std::fabs(io.MouseWheel) > 0.001f) {
            capturedWheel = io.MouseWheel;
            io.MouseWheel = 0.0f; // Consume before any sibling scroll pane sees it
            timer = kDefaultDurationSec;
        }
    }

    // Call immediately after submitting the target InputText widget.
    // Returns wheel delta (> 0 = UP, < 0 = DOWN, 0 = none) for this frame.
    float EndItem(bool inVR,
                  const ImVec2& itemMin,
                  const ImVec2& itemMax,
                  bool itemHovered,
                  bool allowWheel) {
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winSz  = ImGui::GetWindowSize();
        const ImVec2 winMax(winPos.x + winSz.x, winPos.y + winSz.y);
        haloMin = ImVec2(
            std::max(winPos.x + 2.0f, itemMin.x - kHaloPadX),
            std::max(winPos.y + 2.0f, itemMin.y - kHaloPadY));
        haloMax = ImVec2(
            std::min(winMax.x - 2.0f, itemMax.x + kHaloPadX),
            std::min(winMax.y - 2.0f, itemMax.y + kHaloPadY));

        if (!allowWheel) {
            Reset();
            return 0.0f;
        }

        float wheelOut = 0.0f;
        if (inVR && active) {
            wheelOut = capturedWheel;
            capturedWheel = 0.0f;
        } else if (itemHovered && !ImGui::IsAnyMouseDown()) {
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            ImGuiIO& io = ImGui::GetIO();
            if (std::fabs(io.MouseWheel) > 0.001f) {
                wheelOut = io.MouseWheel;
                io.MouseWheel = 0.0f;
                if (inVR) {
                    active = true;
                    timer  = kDefaultDurationSec;
                }
            }
        }

        // Visual capture halo in VR while latched (zero layout shift; gentle fade-out at tail)
        if (inVR && active && haloMax.x > haloMin.x && haloMax.y > haloMin.y) {
            const float fade = std::clamp(timer / 0.25f, 0.0f, 1.0f);
            ImDrawList* dl = ImGui::GetForegroundDrawList();
            dl->PushClipRect(winPos, winMax, true);
            const ImU32 haloFill   = IM_COL32(72, 168, 255, static_cast<int>(26.0f * fade));
            const ImU32 haloBorder = IM_COL32(96, 192, 255, static_cast<int>(145.0f * fade));
            const ImU32 itemGlow   = IM_COL32(120, 212, 255, static_cast<int>(225.0f * fade));
            dl->AddRectFilled(haloMin, haloMax, haloFill, 6.0f);
            dl->AddRect(haloMin, haloMax, haloBorder, 6.0f, 0, 1.5f);
            dl->AddRect(itemMin, itemMax, itemGlow, 3.0f, 0, 2.0f);
            dl->PopClipRect();
        }

#if defined(IMGEE_DISCRETE_WHEEL_INTERVAL_DEFINED)
        if (std::fabs(wheelOut) > 0.001f) {
            wheelOut = ImGui::Detail::ApplyDiscreteWheelRatchet(ImGui::GetItemID(), wheelOut);
        }
#endif
        return wheelOut;
    }
};

} // namespace flywithlua

#endif // FWL_WINDOW_CHROME_H_
