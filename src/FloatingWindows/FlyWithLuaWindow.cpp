/*
 *   FlyWithLuaWindow: Modern ImgWindow (Panel Graphics / OpenGL fallback)
 *   subclass for FlyWithLua.
 */
#include "FlyWithLuaWindow.h"
#include "../FlyWithLua.h"
#include <XPLMDisplay.h>
#include <XPLMGraphics.h>

namespace flwnd {

namespace {
    inline WindowGeometry GetDefaultFlyWithLuaGeometry(int width, int height, XPLMWindowDecoration decoration) {
        return WindowGeometry::FromMainMonitorTopLeft(100, 70, width, height, decoration);
    }

    FlyWithLuaWindow* sCurrentBuildingWindow = nullptr;

    struct ScopedCurrentBuildingWindow {
        FlyWithLuaWindow* prev;
        explicit ScopedCurrentBuildingWindow(FlyWithLuaWindow* w) : prev(sCurrentBuildingWindow) {
            sCurrentBuildingWindow = w;
        }
        ~ScopedCurrentBuildingWindow() {
            sCurrentBuildingWindow = prev;
        }
    };
}

FlyWithLuaWindow* FlyWithLuaWindow::getCurrentBuildingWindow() {
    return sCurrentBuildingWindow;
}

FlyWithLuaWindow::FlyWithLuaWindow(int width, int height, int decoration) :
    FlyWithLuaWindow(
        GetDefaultFlyWithLuaGeometry(width, height, static_cast<XPLMWindowDecoration>(decoration)),
        decoration,
        true)
{
}

FlyWithLuaWindow::FlyWithLuaWindow(const WindowGeometry& geom, int decoration, bool initialVisible) :
    ImgWindow(
        geom,
        static_cast<XPLMWindowDecoration>(decoration),
        xplm_WindowLayerFloatingWindows,
        flywithlua::imgui_mouse_cursors != 0),
    mUseImgCursors(flywithlua::imgui_mouse_cursors != 0)
{
    if (decoration == xplm_WindowDecorationSelfDecorated ||
        decoration == xplm_WindowDecorationSelfDecoratedResizable) {
        // Self-decorated windows have no X-Plane opaque round-rect backdrop behind ImGui;
        // start at 100% opaque so windows never bleed through until explicitly opting into Glass.
        ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w = 1.0f;
    }
    SetWindowTitle("FlyWithLua");
    SetVisible(initialVisible);
}

void FlyWithLuaWindow::invokeBuildCallback() {
    if (stopped) {
        return;
    }

    ScopedCurrentBuildingWindow activeGuard(this);
    try {
        if (doBuild) {
            doBuild(*this);
        }
    } catch (const std::exception &e) {
        if (onError) {
            onError(e.what());
        }
        stopped = true;
    }
}

void FlyWithLuaWindow::buildInterface() {
    invokeBuildCallback();
}

ImGuiWindowFlags_ FlyWithLuaWindow::beforeBegin() {
    auto &io = ImGui::GetIO();
    io.ConfigDebugHighlightIdConflicts = (flywithlua::imgui_debug_popup == 1);
    if (GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable) {
        // X-Plane's invisible resize grab border on SelfDecoratedResizable windows extends ~12px
        // inside left, right, and bottom edges; inset WindowPadding so edge controls and scrollbars
        // never collide with X-Plane's resize cursor while full-bleed backdrops still reach the edges.
        ImGuiStyle &st = ImGui::GetStyle();
        st.WindowPadding = IsInsideSim() ? ImVec2(17.0f, 10.0f) : ImVec2(8.0f, 8.0f);
    }
    if (mGlassManaged) {
        ImGuiStyle &st = ImGui::GetStyle();
        const bool glassActive = mGlassEnabled && IsSelfDecorated() && !IsPoppedOut();
        if (glassActive) {
            st.Colors[ImGuiCol_WindowBg].w = mGlassOpacity;
            if (st.Colors[ImGuiCol_ChildBg].w > 0.01f) {
                st.Colors[ImGuiCol_ChildBg].w = (std::min)(st.Colors[ImGuiCol_ChildBg].w, mGlassOpacity * 0.62f);
            }
        } else {
            st.Colors[ImGuiCol_WindowBg].w = 1.0f;
            if (st.Colors[ImGuiCol_ChildBg].w > 0.01f) {
                st.Colors[ImGuiCol_ChildBg].w = 1.0f;
            }
        }
    }
    ImGuiWindowFlags_ flags = static_cast<ImGuiWindowFlags_>(ImGuiWindowFlags_HorizontalScrollbar);
    if (!mAllowScrolling) {
        flags = static_cast<ImGuiWindowFlags_>(flags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    }
    return flags;
}

void FlyWithLuaWindow::setBuildCallback(BuildCallback cb) {
    doBuild = cb;
}

void FlyWithLuaWindow::setErrorHandler(ErrorHandler eh) {
    onError = eh;
}

void FlyWithLuaWindow::setCloseCallback(CloseCallback cb) {
    onCloseCB = cb;
}

void FlyWithLuaWindow::reportClose() {
    if (onCloseCB) {
        onCloseCB(*this);
    }
}

void FlyWithLuaWindow::setTitle(const char *title) {
    mSavedTitle = title ? title : "";
    SetWindowTitle(mSavedTitle);
}

void FlyWithLuaWindow::setPosition(int posx, int posy) {
    if (!IsInVR()) {
        int winLeft = 0, winTop = 0, winRight = 0, winBot = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&winLeft, &winTop, &winRight, &winBot);
        int curLeft, curTop, curRight, curBottom;
        GetWindowGeometry(curLeft, curTop, curRight, curBottom);
        int w = curRight - curLeft;
        int h = curTop - curBottom;
        SetWindowGeometry(winLeft + posx, winBot + posy + h, winLeft + posx + w, winBot + posy);
    }
}

void FlyWithLuaWindow::setWindowGeometry(int mleft, int mtop, int mright, int mbot) {
    if (!IsInVR()) {
        SetWindowGeometry(mleft, mtop, mright, mbot);
    }
}

void FlyWithLuaWindow::setWindowGeometryOS(int mleft, int mtop, int mright, int mbot) {
    if (!IsInVR() && IsPoppedOut()) {
        SetWindowGeometryOS(mleft, mtop, mright, mbot);
    }
}

void FlyWithLuaWindow::setWindowGeometryVR(int bWidth, int bHeight) {
    if (IsInVR()) {
        SetWindowGeometryVR(bWidth, bHeight);
    }
}

void FlyWithLuaWindow::setResizingLimits(int minwidth, int minheight, int maxwidth, int maxheight) {
    SetWindowResizingLimits(minwidth, minheight, maxwidth, maxheight);
}

void FlyWithLuaWindow::setPositioningMode(int pmode, int monindex) {
    SetWindowPositioningMode(static_cast<XPLMWindowPositioningMode>(pmode), monindex);
}

void FlyWithLuaWindow::setGravity(float inLeftGravity, float inTopGravity, float inRightGravity, float inBottomGravity) {
    if (!IsInVR()) {
        XPLMSetWindowGravity(GetWindowId(), inLeftGravity, inTopGravity, inRightGravity, inBottomGravity);
    }
}

bool FlyWithLuaWindow::isVisible() const {
    return GetVisible();
}

void FlyWithLuaWindow::setVisible(bool visible) {
    SetVisible(visible);
}

bool FlyWithLuaWindow::isPopped() {
    return IsPoppedOut();
}

bool FlyWithLuaWindow::isFront() {
    return IsWindowInFront();
}

void FlyWithLuaWindow::bringToFront() {
    if (!IsInVR()) {
        BringWindowToFront();
    }
}

bool FlyWithLuaWindow::isVR() {
    return IsInVR();
}

void FlyWithLuaWindow::moveFromOrToVR() {
    moveForVR();
}

void FlyWithLuaWindow::setIsCmdVisible(int fCondition) {
    if (!IsInVR()) {
        isCmdVisible = (fCondition == 0);
    }
}

bool FlyWithLuaWindow::getIsCmdVisible() {
    return isCmdVisible;
}

XPLMWindowID FlyWithLuaWindow::getXWindow() {
    return GetWindowId();
}

void FlyWithLuaWindow::requestInputFocus(bool req) {
    SetExplicitKeyboardFocus(req);
    XPLMTakeKeyboardFocus(req ? GetWindowId() : nullptr);
}

bool FlyWithLuaWindow::hasInputFocus() {
    return XPLMHasKeyboardFocus(GetWindowId()) != 0;
}

void FlyWithLuaWindow::boxelsToNative(int x, int y, int &outX, int &outY) {
    outX = x;
    outY = y;
}

} // namespace flwnd

