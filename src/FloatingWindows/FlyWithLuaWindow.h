/*
 *   FlyWithLuaWindow: Modern ImgWindow (Panel Graphics / OpenGL fallback)
 *   subclass for FlyWithLua.
 *
 *   Replaces legacy ImGUIWindow. Automatically handles:
 *   - Panel Graphics (Vulkan/Metal on XP12.4.4+) and OpenGL fallback
 *   - Unified shared font atlas (ImgWindow::sFontAtlas)
 *   - Multi-monitor / high-DPI scaling & coordinate translations
 *   - Native X-Plane VR integration
 */
#ifndef FLOATINGWINDOWS_FLYWITHLUAWINDOW_H_
#define FLOATINGWINDOWS_FLYWITHLUAWINDOW_H_

#include <functional>
#include <string>
#include <memory>
#include "FloatingWindow.h"
#include "ImgWindow.h"

namespace flwnd {

class FlyWithLuaWindow : public FloatingWindow, public ImgWindow {
public:
    using BuildCallback = std::function<void(FlyWithLuaWindow &)>;
    using ErrorHandler = std::function<void(const std::string &)>;

    FlyWithLuaWindow(int width, int height, int decoration);
    virtual ~FlyWithLuaWindow() = default;

    // Lifecycle & managed-chrome hooks (overridden by FWLLuiGeeWindow)
    virtual bool isLuiGeeManaged() const { return false; }
    virtual bool shouldDestroyWhenHidden() const { return !isCmdVisible; }
    virtual void onFlightLoopTick() { processPendingPositionMode(); }
    virtual void flushPrefs() {}

    // FloatingWindow interface overrides
    void setTitle(const char *title) override;
    void setPosition(int posx, int posy) override;
    bool isVisible() const override;
    void setVisible(bool visible) override;
    void moveFromOrToVR() override;
    void requestInputFocus(bool req) override;
    bool hasInputFocus() override;
    void reportClose() override;
    void boxelsToNative(int x, int y, int &outX, int &outY) override;

    bool isPopped() override;
    bool isFront() override;
    void bringToFront() override;
    void setResizingLimits(int minwidth, int minheight, int maxwidth, int maxheight) override;
    void setPositioningMode(int pmode, int monindex) override;
    void setGravity(float inLeftGravity, float inTopGravity, float inRightGravity, float inBottomGravity) override;
    void setWindowGeometry(int mleft, int mtop, int mright, int mbot) override;
    void setWindowGeometryOS(int mleft, int mtop, int mright, int mbot) override;
    void setWindowGeometryVR(int bWidth, int bHeight) override;
    bool isVR() override;
    void setIsCmdVisible(int fCondition) override;
    bool getIsCmdVisible() override;

    XPLMWindowID getXWindow() override;

    void setCloseCallback(CloseCallback cb) override;

    // ImGui builder callbacks
    void setBuildCallback(BuildCallback cb);
    void setErrorHandler(ErrorHandler eh);

    void setImguiCursorHandling(bool enable) {
        mUseImgCursors = enable;
        SetImgCursorHandling(enable);
    }
    bool getImguiCursorHandling() const { return mUseImgCursors; }

    void setScrollingAllowed(bool allow) { mAllowScrolling = allow; }
    bool isScrollingAllowed() const { return mAllowScrolling; }
    const std::string& getSavedTitle() const { return mSavedTitle; }

    void setGlassMode(bool enabled, float opacity) {
        mGlassManaged = true;
        mGlassEnabled = enabled;
        if (opacity > 1.0f) opacity *= 0.01f;
        mGlassOpacity = (opacity < 0.10f) ? 0.10f : ((opacity > 1.0f) ? 1.0f : opacity);
    }
    bool isGlassManaged() const { return mGlassManaged; }
    bool isGlassEnabled() const { return mGlassEnabled; }
    float getGlassOpacity() const { return mGlassOpacity; }

    void requestPendingPositionMode(int mode) { mPendingPositionMode = mode; }
    void processPendingPositionMode() {
        if (mPendingPositionMode >= 0) {
            const int mode = mPendingPositionMode;
            mPendingPositionMode = -1;
            if (mode == xplm_WindowPopOut && IsInsideSim()) {
                GetWindowGeometry(mSavedSimL, mSavedSimT, mSavedSimR, mSavedSimB);
                mHasSavedSimGeom = (mSavedSimR > mSavedSimL && mSavedSimT > mSavedSimB);
            }
            setPositioningMode(mode, -1);
            if (mode == xplm_WindowPopOut && !mSavedTitle.empty()) {
                // SelfDecoratedResizable windows spawn a fresh OS window on Pop-Out with X-Plane's
                // default app title unless SetWindowTitle is re-applied after switching to PopOut.
                SetWindowTitle(mSavedTitle);
            }
            if (mode == xplm_WindowPositionFree && mHasSavedSimGeom) {
                SetWindowGeometry(mSavedSimL, mSavedSimT, mSavedSimR, mSavedSimB);
            }
        }
    }

    void setAutoMarkdownBaseDir(const std::string& dir) { mAutoMarkdownBaseDir = dir; }
    const std::string& getAutoMarkdownBaseDir() const { return mAutoMarkdownBaseDir; }

    void setExplicitMarkdownBaseDir(const std::string& dir) {
        mExplicitMarkdownBaseDir = dir;
        mHasExplicitMarkdownBaseDir = true;
    }
    void clearExplicitMarkdownBaseDir() {
        mExplicitMarkdownBaseDir.clear();
        mHasExplicitMarkdownBaseDir = false;
    }
    bool hasExplicitMarkdownBaseDir() const { return mHasExplicitMarkdownBaseDir; }
    const std::string& getExplicitMarkdownBaseDir() const { return mExplicitMarkdownBaseDir; }

    // ImgWindow overrides
    virtual void buildInterface() override;
    virtual ImGuiWindowFlags_ beforeBegin() override;

    // Returns the FlyWithLuaWindow currently executing buildInterface(), or nullptr outside draw callbacks.
    static FlyWithLuaWindow* getCurrentBuildingWindow();

protected:
    FlyWithLuaWindow(const WindowGeometry& geom, int decoration, bool initialVisible);
    void invokeBuildCallback();

    BuildCallback doBuild;
    ErrorHandler onError;
    CloseCallback onCloseCB;

    bool stopped = false;
    bool isCmdVisible = false;
    bool mUseImgCursors = true;
    bool mAllowScrolling = true;
    bool mGlassManaged = false;
    bool mGlassEnabled = false;
    float mGlassOpacity = 0.85f;
    int mPendingPositionMode = -1;
    int mSavedSimL = 0;
    int mSavedSimT = 0;
    int mSavedSimR = 0;
    int mSavedSimB = 0;
    bool mHasSavedSimGeom = false;
    std::string mSavedTitle;
    bool mHasExplicitMarkdownBaseDir = false;
    std::string mAutoMarkdownBaseDir;
    std::string mExplicitMarkdownBaseDir;
};

} // namespace flwnd

#endif // FLOATINGWINDOWS_FLYWITHLUAWINDOW_H_

