#ifndef FLOATINGWINDOWS_FWLLUIGEEWINDOW_H_
#define FLOATINGWINDOWS_FWLLUIGEEWINDOW_H_

#include "FlyWithLuaWindow.h"
#include "lua.hpp"

#include <map>
#include <string>

namespace flwnd {

enum class LuiGeeChromeStyle {
    Panel = 0,  // Full Row-1 drag bar + fixed-1.0x Row-2 Theme/Glass/Opacity/Zoom bar (collapses cleanly when narrow)
    Widget = 1  // Tight floating widget chrome: Row-1 drag bar + compact [gear] appearance popover, zero Row-2 bloat
};

enum class LuiGeePlacement {
    TopLeft = 0,
    TopCenter,
    TopRight,
    Center,
    BottomLeft,
    BottomCenter,
    BottomRight
};

struct LuiGeeWindowConfig {
    std::string id;                       // Slug for Output/preferences/FlyWithLua/<id>_prefs.ini
    std::string title;                    // Window title (monospace drag bar + OS popped-out title)
    std::string scriptDir;                // Owning Lua script directory (auto Markdown image/link base)
    int width = 560;
    int height = 420;
    int minWidth = 0;                     // 0 -> auto based on chrome style & initial size
    int minHeight = 0;
    bool hasOffsetX = false;
    bool hasOffsetY = false;
    int offsetX = 0;
    int offsetY = 0;
    LuiGeePlacement placement = LuiGeePlacement::TopLeft;
    LuiGeeChromeStyle chromeStyle = LuiGeeChromeStyle::Panel;
    bool resizable = true;                // false -> fixed aspect (decoration=2), Zoom still scales proportionally!
    bool visible = true;
    bool persist = true;                  // true -> read/write <id>_prefs.ini
    bool destroyOnClose = false;          // false -> [X] hides cleanly so command/macro toggles re-show in-place

    // First-run appearance defaults (overridden by saved <id>_prefs.ini on subsequent sessions)
    bool initialGlass = true;             // LuiGee default: transparent Glass ON at 95% on first-ever open
    float initialOpacity = 0.95f;
    int initialTheme = 0;                 // 0=Charcoal, 1=Rusty, 2=Dark, 3=Classic, 4=Paper Light
    bool enableTheme = true;
    bool enableGlass = true;
    bool enableZoom = true;
    bool enableFit = true;                // [Fit] button (shown automatically only when resizable=true)
    bool enableCursorToggle = true;       // Dynamic ImGui cursor pointer toggle button
    bool hasInitialCursors = false;
    bool initialCursors = true;
    float initialZoom = 1.0f;
    float minZoom = 0.75f;
    float maxZoom = 2.00f;
    bool scaleOnZoom = true;

    // Lua callback references (either LUA_REGISTRYINDEX ref or global function name)
    int onBuildRef = LUA_NOREF;
    std::string onBuildName;
    int onFooterRef = LUA_NOREF;
    std::string onFooterName;
    int onCloseRef = LUA_NOREF;
    std::string onCloseName;
};

class FWLLuiGeeWindow : public FlyWithLuaWindow {
public:
    explicit FWLLuiGeeWindow(const LuiGeeWindowConfig& cfg);
    virtual ~FWLLuiGeeWindow();

    // Managed-chrome overrides
    bool isLuiGeeManaged() const override { return true; }
    bool shouldDestroyWhenHidden() const override { return mDestroyOnClose; }
    void onFlightLoopTick() override;
    void flushPrefs() override;
    void releaseLuaRefs(lua_State* L);

    // ImgWindow overrides
    void buildInterface() override;
    ImGuiWindowFlags_ beforeBegin() override;

    // Lua handle binding helpers
    void setLuaHandleRef(int ref, lua_State* ownerL) {
        mLuaHandleRef = ref;
        mOwnerLuaState = ownerL;
    }
    int getLuaHandleRef() const { return mLuaHandleRef; }
    const std::string& getWindowIdSlug() const { return mConfig.id; }

    void setLuiGeeTheme(int idx);
    int getLuiGeeTheme() const { return mThemeIdx; }
    static const char* getThemeName(int idx);
    static int parseThemeName(const std::string& name);

    void setLuiGeeGlass(bool enabled, float opacity, bool hasOpacity);
    bool getLuiGeeGlassEnabled() const { return mGlassOn; }
    float getLuiGeeOpacity() const { return mOpacity; }

    void setLuiGeeZoom(float zoom);
    float getLuiGeeZoom() const { return mContentZoom; }
    void fitToBaseline();

    void setLuiGeeCursors(bool enabled);
    bool getLuiGeeCursors() const { return mCursorsEnabled; }

    std::string getCustomPref(const std::string& key, const std::string& fallback, bool* found = nullptr) const;
    void setCustomPref(const std::string& key, const std::string& value);
    void savePrefsNow();

    void markDestroyedFromLua();

private:
    static WindowGeometry ComputeInitialGeometry(const LuiGeeWindowConfig& cfg,
                                                 const std::map<std::string, std::string>& prefs);
    static std::string BuildPrefsFilePath(const std::string& idSlug);
    static std::map<std::string, std::string> LoadPrefsFile(const std::string& filePath);

    void applyThemeToCurrentContext();
    void applyGlassAlphaToCurrentContext();
    void renderAppearanceControls(bool verticalPopover, bool isLightBg);
    void renderZoomSuite(bool compact);
    bool isAtFittedBaseline() const;
    void renderFitButton(float btnH);
    void renderCursorToggleButton(float btnW, float btnH, bool isLightBg);
    void drawGearIcon(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col) const;
    void drawCursorGlyph(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col, bool filled) const;
    void drawPopGlyph(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col, bool isDockIn) const;
    void invokeLuaCallback(int fnRef, const std::string& fnName, bool syncDataRefs);
    void commitPendingZoomIfNeeded(int measuredChromeW, int measuredChromeH);
    void trackGeometryForPersistence();

    LuiGeeWindowConfig mConfig;
    std::string mPrefsPath;
    std::map<std::string, std::string> mPrefs;
    bool mPrefsDirty = false;
    bool mGeomSavePending = false;
    double mLastGeomChangeTime = -100.0;
    int mLastPersistedL = 0;
    int mLastPersistedT = 0;
    int mLastPersistedR = 0;
    int mLastPersistedB = 0;

    bool mDestroyOnClose = false;
    bool mWasVisibleLastTick = false;
    bool mThemeApplied = false;
    bool mPendingThemeApply = false;
    int mThemeIdx = 0;
    bool mGlassOn = true;
    bool mWasEffectiveGlass = false;
    bool mEffectiveGlassInit = false;
    float mOpacity = 0.95f;
    float mBaseWindowAlpha = 1.0f;
    float mBaseChildAlpha = 0.0f;

    float mContentZoom = 1.0f;
    float mCommittedZoom = 1.0f;
    float mPriorNonDefaultZoom = 1.25f;
    bool mHasPriorZoom = false;
    bool mZoomSliderDragging = false;
    double mLastZoomRepeatTime = -10.0;
    double mVrZoomDebounceUntil = -1.0;
    bool mCursorsEnabled = true;
    int mOriginalWidth = 560;
    int mOriginalHeight = 420;
    int mBaseWidth = 560;
    int mBaseHeight = 420;
    int mLastMeasuredChromeW = 16;
    int mLastMeasuredChromeH = 36;
    int mLastFrameWinW = 0;
    int mLastFrameWinH = 0;
    bool mNeedInitialZoomScale = false;

    bool mHasPriorFitGeom = false;
    int mPriorFitL = 0;
    int mPriorFitT = 0;
    int mPriorFitR = 0;
    int mPriorFitB = 0;
    int mPriorFitBaseW = 0;
    int mPriorFitBaseH = 0;

    int mLuaHandleRef = LUA_NOREF;
    lua_State* mOwnerLuaState = nullptr;
};

// Registers create_luigee_window, luigee_wnd_create, imgui.CreateWindow / create_window
void RegisterLuiGeeWindowAPI(lua_State* L);

// Flushes prefs and releases Lua registry refs before FlyWithLua tears down its Lua VM
void DeinitLuiGeeWindows(lua_State* L);

// Unwraps either a raw FloatingWindow* lightuserdata OR a LuiGeeWindow Lua handle table
FloatingWindow* UnwrapFloatingWindowFromLua(lua_State* L, int index);

} // namespace flwnd

#endif // FLOATINGWINDOWS_FWLLUIGEEWINDOW_H_
