/*
 *   FWLDocWindow: Turnkey X-Plane Markdown Manual & Documentation Window for FlyWithLua.
 *
 *   Subclasses flwnd::FloatingWindow and ImgDocWindow (ImgWindow/contrib/ImgDocWindow.h)
 *   so Lua scripts can instantiate full-featured in-sim documentation windows with:
 *   - Two-row 1.0x header chrome + Nx zoomed ([50%..250%]) Markdown viewport
 *   - Automatic ATX Table-of-Contents section jumper & 1-click scroll return
 *   - Floated Retina figures, captions, and zoom/pan click-to-enlarge lightboxes
 *   - Glass HUD transparency + opacity slider & 5 curated color themes
 *   - Proportional zoom/[Fit] window resizing, Pop-Out <-> In-Sim <-> VR transitions,
 *     and automatic mtime disk hot-reloading
 *   - Full compatibility with standard float_wnd_* lifecycle & Lua reload cleanup
 */
#ifndef FLOATINGWINDOWS_FWLDOCWINDOW_H_
#define FLOATINGWINDOWS_FWLDOCWINDOW_H_

#include "FloatingWindow.h"
#include "../FlyWithLua.h"
#include "../FlyWithLuaImGui.h"
#include "../FWLWindowChrome.h"
#include "contrib/ImgDocWindow.h"
#include <XPLMDisplay.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace flwnd {

#if defined(IMGUI_DOC_VIEWER_H)

void SyncBuiltInDocMenuCheckmarks();

class FWLDocWindow : public FloatingWindow, public ImgDocWindow {
public:
    FWLDocWindow(
        const std::string& windowTitle,
        int width = kDefaultWidth,
        int height = kDefaultHeight,
        int decoration = xplm_WindowDecorationSelfDecoratedResizable,
        bool cursors = (flywithlua::imgui_mouse_cursors != 0),
        const std::string& prefPrefix = std::string())
        : ImgDocWindow(
              windowTitle,
              MakeInitialDocGeometry(width, height, static_cast<XPLMWindowDecoration>(decoration), prefPrefix),
              static_cast<XPLMWindowDecoration>(decoration),
              xplm_WindowLayerFloatingWindows,
              cursors),
          mPrefPrefix(prefPrefix)
    {
        if (!mPrefPrefix.empty()) {
            SetWindowOpacity(0.90f);
            loadPersistedDocPrefs();
        }
        SetVisible(true);
    }

    ~FWLDocWindow() override = default;

    void savePersistedDocPrefsNow(bool includeGeom = true) {
        if (mPrefPrefix.empty()) {
            return;
        }
        const auto& st = GetViewerState();
        const int zoomPct = static_cast<int>(std::lround(st.viewport.zoom * 100.0f));
        const int opPct   = static_cast<int>(std::lround(st.window_opacity * 100.0f));
        const int glassV  = st.transparent_hud ? 1 : 0;
        const int cursV   = st.dynamic_cursors_enabled ? 1 : 0;
        if (zoomPct != mSavedZoomPct) {
            mSavedZoomPct = zoomPct;
            flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Zoom", std::to_string(zoomPct));
        }
        if (st.theme_index != mSavedTheme) {
            mSavedTheme = st.theme_index;
            flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Theme", std::to_string(st.theme_index));
        }
        if (glassV != mSavedGlass) {
            mSavedGlass = glassV;
            flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Glass", glassV ? "1" : "0");
        }
        if (opPct != mSavedOpacityPct) {
            mSavedOpacityPct = opPct;
            flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Opacity", std::to_string(opPct));
        }
        if (cursV != mSavedCursors) {
            mSavedCursors = cursV;
            flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Cursors", cursV ? "1" : "0");
        }
        if (includeGeom && IsInsideSim()) {
            int l = 0, t = 0, r = 0, b = 0;
            GetWindowGeometry(l, t, r, b);
            if (r > l + 100 && t > b + 100 &&
                (l != mSavedL || t != mSavedT || r != mSavedR || b != mSavedB))
            {
                mSavedL = l;
                mSavedT = t;
                mSavedR = r;
                mSavedB = b;
                mGeomSavePending = false;
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%d,%d,%d,%d", l, t, r, b);
                flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Rect", buf);
            }
        }
    }

    // Resolve paths relative to calling Lua script directory first, then FlyWithLua plugin root
    bool LoadMarkdownFileWithScriptDir(const std::string& pathOrRel, const std::string& scriptDir)
    {
        if (!scriptDir.empty() && !pathOrRel.empty()) {
            std::string cand = JoinScriptPath(scriptDir, pathOrRel);
            if (LoadMarkdownFile(cand)) {
                return true;
            }
        }
        return LoadMarkdownFile(pathOrRel);
    }

    void SetCompanionPdfWithScriptDir(const std::string& pdfPathOrUrl, const std::string& scriptDir)
    {
        if (pdfPathOrUrl.empty()) {
            SetCompanionPdfPath("");
            return;
        }
        if (!scriptDir.empty() &&
            pdfPathOrUrl.compare(0, 7, "http://") != 0 &&
            pdfPathOrUrl.compare(0, 8, "https://") != 0 &&
            pdfPathOrUrl.compare(0, 7, "file://") != 0)
        {
            std::string cand = JoinScriptPath(scriptDir, pdfPathOrUrl);
            struct stat st;
            if (stat(cand.c_str(), &st) == 0 && S_ISREG(st.st_mode)) {
                SetCompanionPdfPath(cand);
                return;
            }
        }
        SetCompanionPdfPath(pdfPathOrUrl);
    }

    // FloatingWindow interface overrides
    void setTitle(const char* title) override {
        std::string t = title ? title : "";
        SetWindowTitle(t);
        GetViewerConfig().title = nullptr;
    }

    void setPosition(int posx, int posy) override {
        if (!IsInVR()) {
            int winLeft = 0, winTop = 0, winRight = 0, winBot = 0;
            ImgWindow::GetMainMonitorBoundsGlobal(&winLeft, &winTop, &winRight, &winBot);
            int curLeft = 0, curTop = 0, curRight = 0, curBottom = 0;
            GetWindowGeometry(curLeft, curTop, curRight, curBottom);
            int w = curRight - curLeft;
            int h = curTop - curBottom;
            SetWindowGeometry(winLeft + posx, winBot + posy + h, winLeft + posx + w, winBot + posy);
        }
    }

    bool isVisible() const override { return GetVisible(); }
    void setVisible(bool visible) override { SetVisible(visible); }
    void moveFromOrToVR() override { moveForVR(); }
    void requestInputFocus(bool req) override {
        SetExplicitKeyboardFocus(req);
        XPLMTakeKeyboardFocus(req ? GetWindowId() : nullptr);
    }
    bool hasInputFocus() override { return XPLMHasKeyboardFocus(GetWindowId()) != 0; }

    void reportClose() override {
        if (mOnCloseCB) {
            mOnCloseCB(*this);
        }
    }

    void boxelsToNative(int x, int y, int& outX, int& outY) override {
        outX = x;
        outY = y;
    }

    bool isPopped() override { return IsPoppedOut(); }
    bool isFront() override { return IsWindowInFront(); }
    void bringToFront() override {
        if (!IsInVR()) {
            BringWindowToFront();
        }
    }

    void setResizingLimits(int minwidth, int minheight, int maxwidth, int maxheight) override {
        SetWindowResizingLimits(minwidth, minheight, maxwidth, maxheight);
    }

    void setPositioningMode(int pmode, int monindex) override {
        SetWindowPositioningMode(static_cast<XPLMWindowPositioningMode>(pmode), monindex);
    }

    void setGravity(float inLeftGravity, float inTopGravity, float inRightGravity, float inBottomGravity) override {
        if (!IsInVR()) {
            XPLMSetWindowGravity(GetWindowId(), inLeftGravity, inTopGravity, inRightGravity, inBottomGravity);
        }
    }

    void setWindowGeometry(int mleft, int mtop, int mright, int mbot) override {
        if (!IsInVR()) {
            SetWindowGeometry(mleft, mtop, mright, mbot);
        }
    }

    void setWindowGeometryOS(int mleft, int mtop, int mright, int mbot) override {
        if (!IsInVR() && IsPoppedOut()) {
            SetWindowGeometryOS(mleft, mtop, mright, mbot);
        }
    }

    void setWindowGeometryVR(int bWidth, int bHeight) override {
        if (IsInVR()) {
            SetWindowGeometryVR(bWidth, bHeight);
        }
    }

    bool isVR() override { return IsInVR(); }

    void setIsCmdVisible(int fCondition) override {
        if (!IsInVR()) {
            mIsCmdVisible = (fCondition == 0);
        }
    }

    bool getIsCmdVisible() override { return mIsCmdVisible; }

    XPLMWindowID getXWindow() override { return GetWindowId(); }

    void setCloseCallback(CloseCallback cb) override { mOnCloseCB = cb; }

    void setImguiCursorHandling(bool enabled) {
        GetViewerState().dynamic_cursors_enabled = enabled;
        SetImgCursorHandling(enabled);
    }

protected:
    ImGuiWindowFlags_ beforeBegin() override {
        ImGuiIO& io = ImGui::GetIO();
        if (!io.FontDefault) {
            ImFont* reg = flywithlua::GetFontByName("Roboto-Regular-16");
            if (!reg) reg = flywithlua::GetFontByName("Roboto-Regular");
            if (reg) io.FontDefault = reg;
        }
        io.ConfigDebugHighlightIdConflicts = (flywithlua::imgui_debug_popup == 1);
        ImGuiWindowFlags_ flags = ImgDocWindow::beforeBegin();
        enforceSolidOpaqueWhenNotTransparent();
        if (!mPrefPrefix.empty()) {
            const int cursV = GetViewerState().dynamic_cursors_enabled ? 1 : 0;
            if (cursV != mSavedCursors) {
                mSavedCursors = cursV;
                flywithlua::scu::UpdatePrefInIniFile(mPrefPrefix + "Cursors", cursV ? "1" : "0");
            }
            if (IsInsideSim()) {
                int l = 0, t = 0, r = 0, b = 0;
                GetWindowGeometry(l, t, r, b);
                if (r > l + 100 && t > b + 100) {
                    const double now = ImGui::GetTime();
                    if (l != mLastSeenL || t != mLastSeenT || r != mLastSeenR || b != mLastSeenB) {
                        mLastSeenL = l;
                        mLastSeenT = t;
                        mLastSeenR = r;
                        mLastSeenB = b;
                        mLastGeomChangeTime = now;
                        mGeomSavePending = true;
                    } else if (mGeomSavePending && (now - mLastGeomChangeTime) >= 0.5) {
                        savePersistedDocPrefsNow(true);
                        mGeomSavePending = false;
                    }
                }
            }
        }
        return flags;
    }

    void onDocumentZoomChanged(float /*oldZoom*/, float /*newZoom*/) override {
        if (!mPrefPrefix.empty()) {
            savePersistedDocPrefsNow(true);
        }
    }

    void onDocumentThemeChanged(int /*themeIndex*/, bool /*transparentHud*/, float /*opacity*/) override {
        enforceSolidOpaqueWhenNotTransparent();
        if (!mPrefPrefix.empty()) {
            savePersistedDocPrefsNow(false);
        }
    }

    void onDocumentClosed() override {
        if (!mPrefPrefix.empty()) {
            savePersistedDocPrefsNow(true);
        }
        reportClose();
        SyncBuiltInDocMenuCheckmarks();
    }

private:
    void loadPersistedDocPrefs() {
        const std::string themeStr = flywithlua::ChromeDetail::ReadPrefFromIni(mPrefPrefix + "Theme");
        if (!themeStr.empty()) {
            const int th = std::atoi(themeStr.c_str());
            if (th >= 0 && th < ImGui::DocumentViewerTheme_COUNT) {
                SetTheme(th);
            }
        }
        const std::string glassStr = flywithlua::ChromeDetail::ReadPrefFromIni(mPrefPrefix + "Glass");
        if (!glassStr.empty()) {
            SetTransparentHud(std::atoi(glassStr.c_str()) != 0);
        }
        const std::string opStr = flywithlua::ChromeDetail::ReadPrefFromIni(mPrefPrefix + "Opacity");
        if (!opStr.empty()) {
            const int pct = std::atoi(opStr.c_str());
            if (pct >= 10 && pct <= 100) {
                SetWindowOpacity(static_cast<float>(pct) / 100.0f);
            }
        }
        const std::string zoomStr = flywithlua::ChromeDetail::ReadPrefFromIni(mPrefPrefix + "Zoom");
        if (!zoomStr.empty()) {
            const int pct = std::atoi(zoomStr.c_str());
            if (pct >= 50 && pct <= 250) {
                const float z = static_cast<float>(pct) / 100.0f;
                SetZoom(z, false);
                SetCurrentZoomScale(z);
            }
        }
        const std::string cursStr = flywithlua::ChromeDetail::ReadPrefFromIni(mPrefPrefix + "Cursors");
        if (!cursStr.empty()) {
            setImguiCursorHandling(std::atoi(cursStr.c_str()) != 0);
        }
        const auto& st = GetViewerState();
        mSavedZoomPct    = static_cast<int>(std::lround(st.viewport.zoom * 100.0f));
        mSavedTheme      = st.theme_index;
        mSavedGlass      = st.transparent_hud ? 1 : 0;
        mSavedOpacityPct = static_cast<int>(std::lround(st.window_opacity * 100.0f));
        mSavedCursors    = st.dynamic_cursors_enabled ? 1 : 0;
        if (IsInsideSim()) {
            GetWindowGeometry(mSavedL, mSavedT, mSavedR, mSavedB);
            mLastSeenL = mSavedL;
            mLastSeenT = mSavedT;
            mLastSeenR = mSavedR;
            mLastSeenB = mSavedB;
        }
    }

    static WindowGeometry MakeInitialDocGeometry(
        int width,
        int height,
        XPLMWindowDecoration decoration,
        const std::string& prefPrefix)
    {
        WindowGeometry fallback = MakeDefaultDocGeometry(width, height, decoration);
        if (!prefPrefix.empty()) {
            return flywithlua::LoadPersistedWindowGeometry(
                prefPrefix.c_str(), fallback, kDefaultMinWidth, kDefaultMinHeight);
        }
        return fallback;
    }
    void enforceSolidOpaqueWhenNotTransparent() {
        // Upstream ApplyDocumentViewerTheme leaves stock Dear ImGui theme WindowBg.w (< 1.0f,
        // e.g. 0.94f in Dark, 0.85f in Classic, 0.96f in Charcoal/Rusty) when transparent_hud
        // is false. Force 100% solid WindowBg alpha whenever Transparent HUD is OFF while
        // preserving GetViewerState().window_opacity untouched for the slider.
        if (!GetTransparentHud() || !IsSelfDecorated()) {
            ImGuiStyle& st = ImGui::GetStyle();
            st.Colors[ImGuiCol_WindowBg].w = 1.0f;
            st.Colors[ImGuiCol_Border].w   = 1.0f;
        }
    }
    static WindowGeometry MakeDefaultDocGeometry(int width, int height, XPLMWindowDecoration decoration) {
        return WindowGeometry::Centered(width, height, decoration);
    }

    static std::string JoinScriptPath(const std::string& dir, const std::string& rel) {
        if (dir.empty()) return rel;
        char back = dir[dir.size() - 1];
        if (back == '/' || back == '\\') return dir + rel;
        return dir + "/" + rel;
    }

    CloseCallback mOnCloseCB;
    bool mIsCmdVisible = false;
    std::string mPrefPrefix;
    int mSavedZoomPct = -1;
    int mSavedTheme = -1;
    int mSavedGlass = -1;
    int mSavedOpacityPct = -1;
    int mSavedCursors = -1;
    int mSavedL = 0, mSavedT = 0, mSavedR = 0, mSavedB = 0;
    int mLastSeenL = 0, mLastSeenT = 0, mLastSeenR = 0, mLastSeenB = 0;
    double mLastGeomChangeTime = -100.0;
    bool mGeomSavePending = false;
};

#endif // defined(IMGUI_DOC_VIEWER_H)

} // namespace flwnd

#endif // FLOATINGWINDOWS_FWLDOCWINDOW_H_
