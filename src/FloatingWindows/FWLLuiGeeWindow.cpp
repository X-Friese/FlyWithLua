#include "FWLLuiGeeWindow.h"
#include "FWLIntegration.h"
#include "FWLImGeeBindings.h"
#include "../FlyWithLua.h"
#include "../FlyWithLuaImGui.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "contrib/imgee.h"

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace flwnd {

namespace {

constexpr const char* kLuiGeeWindowMT = "FWL.LuiGeeWindow";
constexpr const char* kRegistryTableName = "_FWL_LUIGEE_WINDOWS";
constexpr const char* kMacroDispatchName = "_FWL_LUIGEE_MACRO_DISPATCH";

static int sCascadeCounter = 0;
static int sNextUid = 1;
static std::vector<FWLLuiGeeWindow*> sLiveLuiGeeWindows;

struct ScopedRestoreImGuiCtx {
    ImGuiContext* prev = nullptr;
    ScopedRestoreImGuiCtx() : prev(ImGui::GetCurrentContext()) {}
    ~ScopedRestoreImGuiCtx() {
        if (prev != nullptr) {
            ImGui::SetCurrentContext(prev);
        }
    }
};

std::string TrimStr(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string LowerStr(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string SanitizeSlug(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prevUnderscore = false;
    for (char c : raw) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc)) {
            out.push_back(static_cast<char>(std::tolower(uc)));
            prevUnderscore = false;
        } else if ((c == '_' || c == '-' || c == ' ' || c == '.') && !out.empty() && !prevUnderscore) {
            out.push_back('_');
            prevUnderscore = true;
        }
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    if (out.empty()) {
        out = "luigee_window";
    }
    return out;
}

std::string PrettifyScriptStem(const std::string& stem) {
    std::string out;
    out.reserve(stem.size() + 4);
    bool capNext = true;
    for (char c : stem) {
        if (c == '_' || c == '-') {
            if (!out.empty() && out.back() != ' ') {
                out.push_back(' ');
            }
            capNext = true;
        } else {
            if (capNext) {
                out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
                capNext = false;
            } else {
                out.push_back(c);
            }
        }
    }
    return out.empty() ? "LuiGee Window" : out;
}

void GetCallerScriptInfo(lua_State* L, std::string& outDir, std::string& outStem) {
    outDir.clear();
    outStem.clear();
    lua_Debug ar = {};
    for (int level = 1; level <= 6; ++level) {
        if (lua_getstack(L, level, &ar) == 0) {
            break;
        }
        if (lua_getinfo(L, "S", &ar) != 0 && ar.source != nullptr && ar.source[0] == '@') {
            std::string src(ar.source + 1);
            const size_t sep = src.find_last_of("/\\");
            std::string filename = (sep != std::string::npos) ? src.substr(sep + 1) : src;
            if (sep != std::string::npos) {
                outDir = src.substr(0, sep + 1);
            }
            const size_t dot = filename.find_last_of('.');
            outStem = (dot != std::string::npos) ? filename.substr(0, dot) : filename;
            break;
        }
    }
    if (outDir.empty()) {
        lua_getglobal(L, "SCRIPT_DIRECTORY");
        if (lua_isstring(L, -1)) {
            outDir = lua_tostring(L, -1);
        }
        lua_pop(L, 1);
    }
}

LuiGeePlacement ParsePlacement(const std::string& raw) {
    std::string s = LowerStr(TrimStr(raw));
    for (char& c : s) {
        if (c == '-' || c == ' ') c = '_';
    }
    if (s == "center" || s == "centered" || s == "middle") return LuiGeePlacement::Center;
    if (s == "top_center" || s == "topcenter" || s == "top") return LuiGeePlacement::TopCenter;
    if (s == "top_right" || s == "topright") return LuiGeePlacement::TopRight;
    if (s == "bottom_left" || s == "bottomleft") return LuiGeePlacement::BottomLeft;
    if (s == "bottom_center" || s == "bottomcenter" || s == "bottom") return LuiGeePlacement::BottomCenter;
    if (s == "bottom_right" || s == "bottomright") return LuiGeePlacement::BottomRight;
    return LuiGeePlacement::TopLeft;
}

float NormalizeZoomBound(float z, float lo, float hi) {
    if (z > 4.0f) {
        z *= 0.01f; // accept percent values like 50, 75, 200
    }
    const float snapped = std::round(z * 20.0f) * 0.05f;
    return std::clamp(snapped, lo, hi);
}

float ClampZoomValue(float z, float minZ = 0.75f, float maxZ = 2.00f) {
    if (z > 4.0f) {
        z *= 0.01f; // accept percent values like 125
    }
    const float snapped = std::round(z * 20.0f) * 0.05f;
    if (snapped < minZ) return minZ;
    if (snapped > maxZ) return maxZ;
    return snapped;
}

float ClampOpacityValue(float op) {
    if (op > 1.0f) {
        op *= 0.01f; // accept percent values like 95
    }
    if (op < 0.10f) return 0.10f;
    if (op > 1.00f) return 1.00f;
    return op;
}

WindowGeometry ClampRectToMonitor(int l, int t, int r, int b, int minW, int minH) {
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    int w = (std::max)(minW, r - l);
    int h = (std::max)(minH, t - b);
    const int maxW = (std::max)(minW, (scrR - scrL) - 40);
    const int maxH = (std::max)(minH, (scrT - scrB) - 60);
    if (w > maxW) w = maxW;
    if (h > maxH) h = maxH;
    if (l < scrL + 10) l = scrL + 10;
    if (l + w > scrR - 10) l = (std::max)(scrL + 10, scrR - 10 - w);
    if (t > scrT - 30) t = scrT - 30;
    if (t - h < scrB + 10) t = (std::min)(scrT - 30, scrB + 10 + h);
    return WindowGeometry(l, t, l + w, t - h);
}

inline bool BeginLuiGeeChild(const char* str_id, const ImVec2& size, ImGuiWindowFlags flags) {
#if defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19100)
    return ImGui::BeginChild(str_id, size, ImGuiChildFlags_None, flags);
#elif defined(IMGUI_VERSION_NUM) && (IMGUI_VERSION_NUM >= 19000)
    return ImGui::BeginChild(str_id, size, ImGuiChildFlags_None, flags);
#else
    return ImGui::BeginChild(str_id, size, false, flags);
#endif
}

inline void SetLuiGeeFontScale(float scale) {
#if defined(IMGEE_INTERNAL_COMPAT_DEFINED)
    ImGui::ImGeeCompat::SetWindowFontScale(scale);
#else
    ImGui::SetWindowFontScale(scale);
#endif
}

} // namespace

// ============================================================================
// FWLLuiGeeWindow Implementation
// ============================================================================

const char* FWLLuiGeeWindow::getThemeName(int idx) {
    static const char* const kNames[5] = {
        "Charcoal", "Rusty", "Dark", "Classic", "Paper Light"
    };
    if (idx < 0 || idx > 4) return kNames[0];
    return kNames[idx];
}

int FWLLuiGeeWindow::parseThemeName(const std::string& name) {
    std::string s = LowerStr(TrimStr(name));
    if (s == "rusty" || s == "bronze" || s == "1") return 1;
    if (s == "dark" || s == "imgui dark" || s == "2") return 2;
    if (s == "classic" || s == "imgui classic" || s == "3") return 3;
    if (s == "light" || s == "paper" || s == "paper light" || s == "paper_light" || s == "paperlight" || s == "4") return 4;
    return 0; // Charcoal
}

std::string FWLLuiGeeWindow::BuildPrefsFilePath(const std::string& idSlug) {
    char prefsBuf[512] = {};
    XPLMGetPrefsPath(prefsBuf);
    std::string baseDir(prefsBuf);
    const size_t sep = baseDir.find_last_of("/\\");
    if (sep != std::string::npos) {
        baseDir = baseDir.substr(0, sep + 1) + "FlyWithLua/";
    } else {
        baseDir = "./Output/preferences/FlyWithLua/";
    }
    return baseDir + SanitizeSlug(idSlug) + "_prefs.ini";
}

std::map<std::string, std::string> FWLLuiGeeWindow::LoadPrefsFile(const std::string& filePath) {
    std::map<std::string, std::string> out;
    if (filePath.empty()) return out;
    std::ifstream ifs(filePath, std::ios::in);
    if (!ifs) return out;
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = TrimStr(line);
        if (t.empty() || t[0] == ';' || t[0] == '#') continue;
        const size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        std::string k = TrimStr(t.substr(0, eq));
        std::string v = TrimStr(t.substr(eq + 1));
        if (!k.empty()) {
            out[k] = v;
        }
    }
    return out;
}

WindowGeometry FWLLuiGeeWindow::ComputeInitialGeometry(const LuiGeeWindowConfig& cfg,
                                                       const std::map<std::string, std::string>& prefs) {
    const XPLMWindowDecoration dec = cfg.resizable
        ? xplm_WindowDecorationSelfDecoratedResizable
        : xplm_WindowDecorationSelfDecorated;
    const int minW = (cfg.minWidth > 0) ? cfg.minWidth : (cfg.chromeStyle == LuiGeeChromeStyle::Widget ? 272 : 380);
    const int minH = (cfg.minHeight > 0) ? cfg.minHeight : (cfg.chromeStyle == LuiGeeChromeStyle::Widget ? 120 : 220);

    // 1. Saved geometry in <id>_prefs.ini always wins for position; for resizable=false
    // fixed-aspect widgets, always keep the script's authoritative (width, height) so
    // layout updates or prior clamps never permanently trap a non-resizable window.
    if (cfg.persist) {
        auto it = prefs.find("Rect");
        if (it != prefs.end() && !it->second.empty()) {
            int l = 0, t = 0, r = 0, b = 0;
            if (std::sscanf(it->second.c_str(), "%d,%d,%d,%d", &l, &t, &r, &b) == 4 &&
                r > l + 100 && t > b + 60) {
                if (!cfg.resizable) {
                    const int w = (std::max)(160, cfg.width);
                    const int h = (std::max)(100, cfg.height);
                    return ClampRectToMonitor(l, t, l + w, t - h, (std::min)(minW, w), (std::min)(minH, h));
                }
                return ClampRectToMonitor(l, t, r, b, (std::min)(minW, cfg.width), (std::min)(minH, cfg.height));
            }
        }
    }

    // 2. Compute monitor-relative placement
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    const int topMargin = 36;
    const int edgeMargin = 24;
    const int w = (std::max)(160, cfg.width);
    const int h = (std::max)(100, cfg.height);

    int l = scrL + 100;
    int t = scrT - 70;

    switch (cfg.placement) {
        case LuiGeePlacement::Center: {
            WindowGeometry c = WindowGeometry::Centered(w, h, dec);
            l = c.left + (cfg.hasOffsetX ? cfg.offsetX : 0);
            t = c.top  - (cfg.hasOffsetY ? cfg.offsetY : 0);
            break;
        }
        case LuiGeePlacement::TopCenter: {
            l = scrL + ((scrR - scrL) - w) / 2 + (cfg.hasOffsetX ? cfg.offsetX : 0);
            t = scrT - (cfg.hasOffsetY ? cfg.offsetY : topMargin + 20);
            break;
        }
        case LuiGeePlacement::TopRight: {
            l = scrR - w - (cfg.hasOffsetX ? cfg.offsetX : edgeMargin);
            t = scrT - (cfg.hasOffsetY ? cfg.offsetY : topMargin + 20);
            break;
        }
        case LuiGeePlacement::BottomLeft: {
            l = scrL + (cfg.hasOffsetX ? cfg.offsetX : edgeMargin);
            t = scrB + h + (cfg.hasOffsetY ? cfg.offsetY : edgeMargin);
            break;
        }
        case LuiGeePlacement::BottomCenter: {
            l = scrL + ((scrR - scrL) - w) / 2 + (cfg.hasOffsetX ? cfg.offsetX : 0);
            t = scrB + h + (cfg.hasOffsetY ? cfg.offsetY : edgeMargin);
            break;
        }
        case LuiGeePlacement::BottomRight: {
            l = scrR - w - (cfg.hasOffsetX ? cfg.offsetX : edgeMargin);
            t = scrB + h + (cfg.hasOffsetY ? cfg.offsetY : edgeMargin);
            break;
        }
        case LuiGeePlacement::TopLeft:
        default: {
            int ox = cfg.hasOffsetX ? cfg.offsetX : (100 + (sCascadeCounter % 6) * 32);
            int oy = cfg.hasOffsetY ? cfg.offsetY : (70  + (sCascadeCounter % 6) * 28);
            if (!cfg.hasOffsetX && !cfg.hasOffsetY) {
                ++sCascadeCounter;
            }
            WindowGeometry tl = WindowGeometry::FromMainMonitorTopLeft(ox, oy, w, h, dec);
            l = tl.left;
            t = tl.top;
            break;
        }
    }

    return ClampRectToMonitor(l, t, l + w, t - h, (std::min)(minW, w), (std::min)(minH, h));
}

FWLLuiGeeWindow::FWLLuiGeeWindow(const LuiGeeWindowConfig& cfg)
    : FlyWithLuaWindow(
          ComputeInitialGeometry(cfg, cfg.persist ? LoadPrefsFile(BuildPrefsFilePath(cfg.id))
                                                  : std::map<std::string, std::string>()),
          cfg.resizable ? xplm_WindowDecorationSelfDecoratedResizable
                        : xplm_WindowDecorationSelfDecorated,
          cfg.visible),
      mConfig(cfg),
      mDestroyOnClose(cfg.destroyOnClose),
      mWasVisibleLastTick(cfg.visible)
{
    sLiveLuiGeeWindows.push_back(this);

    ImGui::GetIO().IniFilename = nullptr;
    setTitle(cfg.title.c_str());
    setScrollingAllowed(false);
    if (!cfg.scriptDir.empty()) {
        setAutoMarkdownBaseDir(cfg.scriptDir);
    }

    // Configure unified ImGee::WindowChrome (Layer 2 + Layer 3 ImgWindowChrome.h)
    mChromeConfig.tier                  = (cfg.chromeStyle == LuiGeeChromeStyle::Widget)
        ? ImGui::WindowChromeTier::Widget
        : ImGui::WindowChromeTier::Panel;
    mChromeConfig.width_policy          = cfg.adaptiveCollapse
        ? ImGui::WindowChromeWidthPolicy::AdaptiveCollapse
        : ImGui::WindowChromeWidthPolicy::MinWidthLock;
    mChromeConfig.title                 = mSavedTitle.empty() ? nullptr : mSavedTitle.c_str();
    mChromeConfig.id_prefix             = "##FWLLuiGeeChrome";
    mChromeConfig.min_zoom              = cfg.minZoom;
    mChromeConfig.max_zoom              = cfg.maxZoom;
    mChromeConfig.default_zoom          = 1.00f;
    mChromeConfig.zoom_wheel_step       = 0.05f;
    mChromeConfig.zoom_button_step      = 0.05f;
    mChromeConfig.zoom_commit_delay_sec = 0.325f;
    mChromeConfig.glass_opacity_min     = 0.10f;
    mChromeConfig.glass_opacity_max     = 1.00f;
    mChromeConfig.glass_opacity_default = 0.95f;
    mChromeConfig.opaque_sat_min        = 0.00f;
    mChromeConfig.opaque_sat_max        = 1.00f;
    mChromeConfig.opaque_sat_default    = 1.00f;
    mChromeConfig.opacity_wheel_step    = 0.02f;
    mChromeConfig.enable_row1           = true;
    mChromeConfig.enable_close_button   = true;
    mChromeConfig.enable_popout_button  = true;
    mChromeConfig.enable_zoom           = cfg.enableZoom;
    mChromeConfig.enable_fit            = cfg.enableFit;
    mChromeConfig.enable_theme          = cfg.enableTheme;
    mChromeConfig.enable_glass          = cfg.enableGlass;
    mChromeConfig.enable_opacity        = cfg.enableGlass;
    mChromeConfig.enable_cursor_toggle  = cfg.enableCursorToggle;
    mChromeConfig.show_separator        = true;

    mChromeState.theme_index       = std::clamp(cfg.initialTheme, 0, 4);
    mChromeState.glass_on          = cfg.initialGlass;
    mChromeState.glass_opacity     = ClampOpacityValue(cfg.initialOpacity);
    mChromeState.opaque_saturation = 1.00f;
    mChromeState.dynamic_cursors   = cfg.hasInitialCursors ? cfg.initialCursors : (flywithlua::imgui_mouse_cursors != 0);
    mChromeState.viewport.min_zoom = cfg.minZoom;
    mChromeState.viewport.max_zoom = cfg.maxZoom;
    mChromeState.SetZoom(ClampZoomValue(cfg.initialZoom, cfg.minZoom, cfg.maxZoom));

    // Resizing limits: keep resizable widgets wide enough (>= 272 boxels when baseline permits)
    // so the left-shifted [Gear] configurator popover (including [Fit]) stays unclipped,
    // while still allowing full minZoom..maxZoom scaling on fixed-aspect (resizable=false) widgets.
    const float minFactor = (std::min)(0.70f, mConfig.minZoom);
    const int defaultMinW = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? (cfg.resizable ? 272 : 200) : 340;
    const int defaultMinH = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 100 : 200;
    int minW = 0;
    if (cfg.minWidth > 0) {
        minW = cfg.minWidth;
    } else if (cfg.chromeStyle == LuiGeeChromeStyle::Widget && cfg.resizable) {
        minW = (std::min)(defaultMinW, (std::max)(220, cfg.width));
    } else {
        minW = (std::min)(defaultMinW, static_cast<int>(cfg.width * minFactor));
    }
    int minH = (cfg.minHeight > 0) ? cfg.minHeight : (std::min)(defaultMinH, static_cast<int>(cfg.height * minFactor));
    minW = (std::max)(140, minW);
    minH = (std::max)(80, minH);
    SetWindowResizingLimits(minW, minH, 10000, 10000);

    bool hadSavedRect = false;
    if (mConfig.persist && !mConfig.id.empty()) {
        mPrefsPath = BuildPrefsFilePath(mConfig.id);
        mPrefs = LoadPrefsFile(mPrefsPath);
        hadSavedRect = (mPrefs.find("Rect") != mPrefs.end());

        auto itTheme = mPrefs.find("Theme");
        if (itTheme != mPrefs.end() && !itTheme->second.empty()) {
            mChromeState.theme_index = parseThemeName(itTheme->second);
        }
        auto itGlass = mPrefs.find("Glass");
        if (itGlass != mPrefs.end() && !itGlass->second.empty()) {
            mChromeState.glass_on = (std::atoi(itGlass->second.c_str()) != 0);
        }
        auto itOp = mPrefs.find("Opacity");
        if (itOp != mPrefs.end() && !itOp->second.empty()) {
            int pct = std::atoi(itOp->second.c_str());
            if (pct >= 10 && pct <= 100) {
                mChromeState.glass_opacity = static_cast<float>(pct) / 100.0f;
            }
        }
        auto itSat = mPrefs.find("Saturation");
        if (itSat != mPrefs.end() && !itSat->second.empty()) {
            int pct = std::atoi(itSat->second.c_str());
            if (pct >= 0 && pct <= 100) {
                mChromeState.opaque_saturation = static_cast<float>(pct) / 100.0f;
            }
        }
        auto itZoom = mPrefs.find("Zoom");
        if (itZoom != mPrefs.end() && !itZoom->second.empty() && mConfig.enableZoom) {
            const int minPct = static_cast<int>(std::round(mConfig.minZoom * 100.0f));
            const int maxPct = static_cast<int>(std::round(mConfig.maxZoom * 100.0f));
            int pct = std::atoi(itZoom->second.c_str());
            if (pct >= minPct && pct <= maxPct) {
                mChromeState.SetZoom(ClampZoomValue(static_cast<float>(pct) / 100.0f, mConfig.minZoom, mConfig.maxZoom));
            }
        }
        auto itCursors = mPrefs.find("Cursors");
        if (itCursors != mPrefs.end() && !itCursors->second.empty()) {
            mChromeState.dynamic_cursors = (std::atoi(itCursors->second.c_str()) != 0);
        }
    }
    setImguiCursorHandling(mChromeState.dynamic_cursors);

    // Seed Layer-1 ImgWindow two-baseline dimensions cleanly
    const int origW = (std::max)(160, cfg.width);
    const int origH = (std::max)(100, cfg.height);
    const int estChromeW = 34;
    const int estChromeH = (mConfig.chromeStyle == LuiGeeChromeStyle::Widget) ? 40 : 76;
    SetUnscaledChrome(estChromeW, estChromeH);
    SetBaselineWindowSize(origW, origH);

    const float targetZoom = mChromeState.GetZoom();
    if (hadSavedRect && mConfig.resizable) {
        // Saved rect on a user-resizable window already reflects the saved zoom level.
        SetCurrentZoomScale(targetZoom);
    } else if (mConfig.enableZoom && mConfig.scaleOnZoom && std::fabs(targetZoom - 1.0f) > 0.005f) {
        // Fresh window or fixed-aspect (resizable=false) widget: scale from exact 1.0x baseline on Frame 1.
        SetCurrentZoomScale(1.0f);
        mNeedInitialZoomScale = true;
    } else {
        SetCurrentZoomScale(targetZoom);
    }

    if (IsInsideSim()) {
        GetWindowGeometry(mLastPersistedL, mLastPersistedT, mLastPersistedR, mLastPersistedB);
    }

    applyThemeToCurrentContext();
    if (cfg.visible) {
        moveFromOrToVR();
    }
}

FWLLuiGeeWindow::~FWLLuiGeeWindow() {
    flushPrefs();
    auto it = std::find(sLiveLuiGeeWindows.begin(), sLiveLuiGeeWindows.end(), this);
    if (it != sLiveLuiGeeWindows.end()) {
        sLiveLuiGeeWindows.erase(it);
    }
}

void FWLLuiGeeWindow::releaseLuaRefs(lua_State* L) {
    const bool sameState = (L != nullptr && L == mOwnerLuaState);
    if (sameState) {
        if (mConfig.onBuildRef != LUA_NOREF) {
            luaL_unref(L, LUA_REGISTRYINDEX, mConfig.onBuildRef);
        }
        if (mConfig.onFooterRef != LUA_NOREF) {
            luaL_unref(L, LUA_REGISTRYINDEX, mConfig.onFooterRef);
        }
        if (mConfig.onCloseRef != LUA_NOREF) {
            luaL_unref(L, LUA_REGISTRYINDEX, mConfig.onCloseRef);
        }
        if (mLuaHandleRef != LUA_NOREF) {
            luaL_unref(L, LUA_REGISTRYINDEX, mLuaHandleRef);
        }
    }
    mConfig.onBuildRef = LUA_NOREF;
    mConfig.onFooterRef = LUA_NOREF;
    mConfig.onCloseRef = LUA_NOREF;
    mLuaHandleRef = LUA_NOREF;
    mOwnerLuaState = nullptr;
}

void FWLLuiGeeWindow::markDestroyedFromLua() {
    flushPrefs();
    mDestroyOnClose = true;
    setVisible(false);
}

void FWLLuiGeeWindow::savePrefsNow() {
    if (!mConfig.persist || mPrefsPath.empty()) {
        return;
    }
    if (IsInsideSim()) {
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        if (r > l + 60 && t > b + 40) {
            mLastPersistedL = l;
            mLastPersistedT = t;
            mLastPersistedR = r;
            mLastPersistedB = b;
            char rectBuf[96];
            std::snprintf(rectBuf, sizeof(rectBuf), "%d,%d,%d,%d", l, t, r, b);
            mPrefs["Rect"] = rectBuf;
        }
    }
    mPrefs["Theme"] = getThemeName(mChromeState.theme_index);
    mPrefs["Glass"] = mChromeState.glass_on ? "1" : "0";
    mPrefs["Opacity"] = std::to_string(static_cast<int>(std::round(mChromeState.glass_opacity * 100.0f)));
    mPrefs["Saturation"] = std::to_string(static_cast<int>(std::round(mChromeState.opaque_saturation * 100.0f)));
    mPrefs["Zoom"] = std::to_string(static_cast<int>(std::round(mChromeState.GetZoom() * 100.0f)));
    mPrefs["Cursors"] = mChromeState.dynamic_cursors ? "1" : "0";

    try {
        std::filesystem::path p(mPrefsPath);
        if (p.has_parent_path()) {
            std::error_code ec;
            std::filesystem::create_directories(p.parent_path(), ec);
        }
        std::ofstream ofs(mPrefsPath, std::ios::out | std::ios::trunc);
        if (ofs) {
            ofs << "# FlyWithLua LuiGee Window Preferences (" << mConfig.id << ")\n";
            for (const auto& kv : mPrefs) {
                ofs << kv.first << "=" << kv.second << "\n";
            }
        }
    } catch (...) {
        // Never crash X-Plane on disk permission errors
    }
    mPrefsDirty = false;
    mGeomSavePending = false;
}

void FWLLuiGeeWindow::flushPrefs() {
    if (mPrefsDirty || mGeomSavePending) {
        savePrefsNow();
    }
}

void FWLLuiGeeWindow::setLuiGeeTheme(int idx) {
    mChromeState.theme_index = std::clamp(idx, 0, 4);
    mThemeApplied = false;
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::setLuiGeeGlass(bool enabled, float opacity, bool hasOpacity) {
    mChromeState.glass_on = enabled;
    if (hasOpacity) {
        if (enabled) {
            mChromeState.glass_opacity = ClampOpacityValue(opacity);
        } else {
            mChromeState.opaque_saturation = std::clamp(opacity, 0.0f, 1.0f);
        }
    }
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::setLuiGeeZoom(float zoom) {
    if (!mConfig.enableZoom) return;
    const float oldZ = mChromeState.GetZoom();
    const float nextZ = ClampZoomValue(zoom, mConfig.minZoom, mConfig.maxZoom);
    if (std::fabs(nextZ - 1.0f) > 0.005f) {
        mChromeState.viewport.last_zoom = nextZ;
    }
    mChromeState.SetZoom(nextZ);
    SetCurrentZoomScale(mChromeState.GetZoom());
    if (mConfig.scaleOnZoom && std::fabs(nextZ - oldZ) > 0.0005f) {
        ScaleWindowGeometry(oldZ, nextZ);
    }
    mNeedInitialZoomScale = false;
    trackGeometryForPersistence();
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::fitToBaseline() {
    if (mConfig.resizable && mConfig.scaleOnZoom) {
        FitToBaselineOrUndo();
        mNeedInitialZoomScale = false;
        trackGeometryForPersistence();
        mPrefsDirty = true;
        savePrefsNow();
    }
}

void FWLLuiGeeWindow::setLuiGeeCursors(bool enabled) {
    mChromeState.dynamic_cursors = enabled;
    setImguiCursorHandling(enabled);
    if (!enabled && ImGui::GetCurrentContext() != nullptr) {
        ImGui::GetIO().MouseDrawCursor = false;
    }
    mPrefsDirty = true;
    savePrefsNow();
}

std::string FWLLuiGeeWindow::getCustomPref(const std::string& key, const std::string& fallback, bool* found) const {
    auto it = mPrefs.find(key);
    if (it != mPrefs.end()) {
        if (found) *found = true;
        return it->second;
    }
    if (found) *found = false;
    return fallback;
}

void FWLLuiGeeWindow::setCustomPref(const std::string& key, const std::string& value) {
    if (key.empty()) return;
    mPrefs[key] = value;
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::applyThemeToCurrentContext() {
    ImGui::ApplyWindowChromeTheme(mChromeState.theme_index);
    const ImGuiStyle& st = ImGui::GetStyle();
    mBaseWindowAlpha = st.Colors[ImGuiCol_WindowBg].w;
    mBaseChildAlpha  = st.Colors[ImGuiCol_ChildBg].w;
    mThemeApplied = true;
    const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
        *this, mConfig.resizable, mConfig.scaleOnZoom, WindowAnchor::TopLeft(), 0.0f);
    applyGlassAlphaToCurrentContext(host);
}

void FWLLuiGeeWindow::applyGlassAlphaToCurrentContext(const ImGui::WindowChromeHost& host) {
    ImgWindowChrome::ApplyWindowBgAlpha(host, mChromeState);
    ImGuiStyle& st = ImGui::GetStyle();
    const float a = st.Colors[ImGuiCol_WindowBg].w;
    if (mBaseChildAlpha > 0.0f) {
        const float scaledChild = (mBaseWindowAlpha > 0.001f)
            ? (mBaseChildAlpha * (a / mBaseWindowAlpha))
            : (mBaseChildAlpha * a);
        st.Colors[ImGuiCol_ChildBg].w = (std::max)(0.0f, (std::min)(mBaseChildAlpha, (std::min)(scaledChild, a)));
    } else {
        st.Colors[ImGuiCol_ChildBg].w = 0.0f;
    }
}

void FWLLuiGeeWindow::onFlightLoopTick() {
    processPendingPositionMode();

    const bool nowVisible = isVisible();
    if (mWasVisibleLastTick && !nowVisible) {
        flushPrefs();
        invokeLuaCallback(mConfig.onCloseRef, mConfig.onCloseName, false);
    }
    mWasVisibleLastTick = nowVisible;

    if (mGeomSavePending) {
        const double now = static_cast<double>(XPLMGetElapsedTime());
        if ((now - mLastGeomChangeTime) >= 0.6) {
            savePrefsNow();
        }
    }
}

void FWLLuiGeeWindow::trackGeometryForPersistence() {
    if (!mConfig.persist || !IsInsideSim()) {
        return;
    }
    int l = 0, t = 0, r = 0, b = 0;
    GetWindowGeometry(l, t, r, b);
    if (l != mLastPersistedL || t != mLastPersistedT || r != mLastPersistedR || b != mLastPersistedB) {
        mLastPersistedL = l;
        mLastPersistedT = t;
        mLastPersistedR = r;
        mLastPersistedB = b;
        mLastGeomChangeTime = static_cast<double>(XPLMGetElapsedTime());
        mGeomSavePending = true;
    }
}

ImGuiWindowFlags_ FWLLuiGeeWindow::beforeBegin() {
    auto& io = ImGui::GetIO();
    io.ConfigDebugHighlightIdConflicts = (flywithlua::imgui_debug_popup == 1);

    const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
        *this, mConfig.resizable, mConfig.scaleOnZoom, WindowAnchor::TopLeft(), 0.0f);
    if (!mThemeApplied) {
        applyThemeToCurrentContext();
    } else {
        applyGlassAlphaToCurrentContext(host);
    }

    ImGuiStyle& st = ImGui::GetStyle();
    if (GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable) {
        st.WindowPadding = IsInsideSim() ? ImVec2(17.0f, 10.0f) : ImVec2(8.0f, 8.0f);
    } else {
        st.WindowPadding = ImVec2(8.0f, 8.0f);
    }

    return static_cast<ImGuiWindowFlags_>(ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void FWLLuiGeeWindow::invokeLuaCallback(int fnRef, const std::string& fnName, bool syncDataRefs) {
    if (!flywithlua::LuaIsRunning || flywithlua::FWLLua == nullptr) {
        return;
    }
    if (fnRef == LUA_NOREF && fnName.empty()) {
        return;
    }

    lua_State* L = flywithlua::FWLLua;
    const int savedTop = lua_gettop(L);

    if (fnRef != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, fnRef);
    } else {
        lua_getglobal(L, fnName.c_str());
    }

    if (!lua_isfunction(L, -1)) {
        lua_settop(L, savedTop);
        return;
    }

    // Pass the LuiGee Lua handle table as arg 1 (plus boxel left, bottom for legacy convenience)
    if (mLuaHandleRef != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, mLuaHandleRef);
    } else {
        lua_pushlightuserdata(L, static_cast<FloatingWindow*>(this));
    }
    int l = 0, t = 0, r = 0, b = 0;
    XPLMGetWindowGeometry(getXWindow(), &l, &t, &r, &b);
    lua_pushinteger(L, l);
    lua_pushinteger(L, b);

    if (syncDataRefs) {
        flywithlua::CopyDataRefsToLua();
    }
    const int status = lua_pcall(L, 3, 0, 0);
    if (status != 0) {
        const char* err = lua_tostring(L, -1);
        std::string msg = err ? err : "unknown Lua error in LuiGee window callback";
        flywithlua::logMsg(logToDevCon, "FlyWithLua LuiGee Window Error: " + msg);
        flywithlua::LuaIsRunning = false;
    } else if (syncDataRefs) {
        flywithlua::CopyDataRefsToXPlane();
    }

    lua_settop(L, savedTop);
}

void FWLLuiGeeWindow::buildInterface() {
    if (stopped) {
        return;
    }

    // Install active-window scope so ImGee helpers (ShowImGeeDemoContent, Markdown base dir, etc.) see this window
    const char* autoBase = getAutoMarkdownBaseDir().empty() ? nullptr : getAutoMarkdownBaseDir().c_str();
    const char* explicitBase = hasExplicitMarkdownBaseDir()
        ? (getExplicitMarkdownBaseDir().empty() ? "" : getExplicitMarkdownBaseDir().c_str())
        : nullptr;
    flywithlua::ScopedMarkdownWindowBaseDir mdScope(autoBase, explicitBase);

    mChromeConfig.title = mSavedTitle.empty() ? nullptr : mSavedTitle.c_str();
    const ImGui::WindowChromeHost host = ImgWindowChrome::MakeHost(
        *this, mConfig.resizable, mConfig.scaleOnZoom, WindowAnchor::TopLeft(), 0.0f);

    // 1. Unified neutral opaque backdrop (luminance-aware for light/dark themes when Glass is OFF or Popped Out)
    ImGui::DrawWindowChromeBackdrop(host, mChromeState);

    // 2. Unified ImGee WindowChrome Bar (Level 1 Panel / Level 2 Widget + binary AdaptiveCollapse + Configurator)
    ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");
    if (!smallFont) smallFont = flywithlua::GetFontByName("Roboto-Regular");
    ImFont* bodyFont  = flywithlua::GetFontByName("Roboto-Regular-16");
    if (!bodyFont) bodyFont = flywithlua::GetFontByName("Roboto-Regular");

    if (smallFont) ImGui::PushFont(smallFont);
    const ImGui::WindowChromeActions act = ImGui::DrawWindowChromeBar(mChromeConfig, host, mChromeState);
    if (smallFont) ImGui::PopFont();

    // Measure true 1.0x unscaled chrome (top bar + window padding + optional footer) BEFORE
    // ApplyActions runs ScaleWindowGeometry() / FitToBaselineOrUndo() so zoom math never drifts.
    const ImVec2 winSz = ImGui::GetWindowSize();
    const bool hasFooter = (mConfig.onFooterRef != LUA_NOREF || !mConfig.onFooterName.empty());
    const float footerReserve = hasFooter ? (ImGui::GetFrameHeightWithSpacing() + 8.0f) : 0.0f;
    const ImVec2 availBeforeBody = ImGui::GetContentRegionAvail();
    const float bodyH = (std::max)(24.0f, availBeforeBody.y - footerReserve);
    const int measuredChromeW = static_cast<int>(std::round((std::max)(8.0f, winSz.x - availBeforeBody.x)));
    const int measuredChromeH = static_cast<int>(std::round((std::max)(24.0f, winSz.y - bodyH)));
    if (measuredChromeW != GetUnscaledChromeWidth() || measuredChromeH != GetUnscaledChromeHeight()) {
        SetUnscaledChrome(measuredChromeW, measuredChromeH);
    }

    ImGui::WindowChromeActions actAdjusted = act;
    actAdjusted.measured_chrome_h = static_cast<float>(measuredChromeH);

    // 3. Apply Layer-3 ImgWindow actions (drag area, two-baseline ScaleWindowGeometry, [Fit]/Undo, VR-safe DeferPositioningMode, Theme)
    ImgWindowChrome::ApplyActions(*this, mChromeConfig, host, mChromeState, actAdjusted, true, false);

    if (act.theme_changed) {
        const ImGuiStyle& st = ImGui::GetStyle();
        mBaseWindowAlpha = st.Colors[ImGuiCol_WindowBg].w;
        mBaseChildAlpha  = st.Colors[ImGuiCol_ChildBg].w;
        mThemeApplied = true;
    }
    if (act.theme_changed || act.glass_changed || act.opacity_changed) {
        applyGlassAlphaToCurrentContext(host);
    }
    if (act.cursors_changed) {
        setImguiCursorHandling(mChromeState.dynamic_cursors);
        if (!mChromeState.dynamic_cursors && ImGui::GetCurrentContext() != nullptr) {
            ImGui::GetIO().MouseDrawCursor = false;
        }
    }
    if (act.theme_changed || act.glass_changed || act.opacity_changed ||
        act.zoom_committed || act.cursors_changed || act.fit_requested)
    {
        mPrefsDirty = true;
        savePrefsNow();
    }

    // 4. BODY REGION: Proportionally Zoomed Scrollable Child
    if (mNeedInitialZoomScale) {
        mNeedInitialZoomScale = false;
        const float targetZ = mChromeState.GetZoom();
        if (mConfig.enableZoom && mConfig.scaleOnZoom && std::fabs(targetZ - 1.0f) > 0.001f) {
            ScaleWindowGeometry(1.0f, targetZ);
        }
    }

    if (bodyFont) ImGui::PushFont(bodyFont);
    if (BeginLuiGeeChild("##LuiGeeBody", ImVec2(0.0f, bodyH), ImGuiWindowFlags_None)) {
        const float bodyZoom = mConfig.enableZoom ? mChromeState.GetZoom() : 1.0f;
        SetLuiGeeFontScale(bodyZoom);

        // Scale layout spacing/padding proportionally with bodyZoom so widgets, tables,
        // and Markdown blocks track ScaleWindowGeometry() cleanly from 50% to 250%.
        const bool scaleStyle = (std::fabs(bodyZoom - 1.0f) > 0.001f);
        if (scaleStyle) {
            const ImGuiStyle& baseStyle = ImGui::GetStyle();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
                ImVec2(baseStyle.ItemSpacing.x * bodyZoom, baseStyle.ItemSpacing.y * bodyZoom));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,
                ImVec2(baseStyle.ItemInnerSpacing.x * bodyZoom, baseStyle.ItemInnerSpacing.y * bodyZoom));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                ImVec2(baseStyle.FramePadding.x * bodyZoom, baseStyle.FramePadding.y * bodyZoom));
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,
                ImVec2(baseStyle.CellPadding.x * bodyZoom, baseStyle.CellPadding.y * bodyZoom));
            ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing,
                baseStyle.IndentSpacing * bodyZoom);
        }

        // Set active building window so imgui.ShowImGeeDemoContent() / Lua hooks see this window
        ImGui::PushID("##fwl_luigee_body");
        doBuild = [this](FlyWithLuaWindow&) {
            invokeLuaCallback(mConfig.onBuildRef, mConfig.onBuildName, true);
        };
        invokeBuildCallback();
        doBuild = nullptr;
        ImGui::PopID();

        if (scaleStyle) {
            ImGui::PopStyleVar(5);
        }
        SetLuiGeeFontScale(1.0f);
    }
    ImGui::EndChild();
    if (bodyFont) ImGui::PopFont();

    // 5. Optional fixed-1.0x Footer callback
    if (hasFooter) {
        ImGui::Separator();
        if (smallFont) ImGui::PushFont(smallFont);
        invokeLuaCallback(mConfig.onFooterRef, mConfig.onFooterName, true);
        if (smallFont) ImGui::PopFont();
    }

    trackGeometryForPersistence();

    if (act.close_requested) {
        setVisible(false);
    }
}

// ============================================================================
// Lua Handle Methods & Registration
// ============================================================================

namespace {

FWLLuiGeeWindow* CheckLuiGeeWindow(lua_State* L, int idx) {
    FloatingWindow* fw = UnwrapFloatingWindowFromLua(L, idx);
    return dynamic_cast<FWLLuiGeeWindow*>(fw);
}

int LGShow(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->setVisible(true);
        w->bringToFront();
        w->moveFromOrToVR();
    }
    return 0;
}

int LGHide(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->flushPrefs();
        w->setVisible(false);
    }
    return 0;
}

int LGToggle(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const bool nextVis = !w->isVisible();
        if (!nextVis) {
            w->flushPrefs();
        }
        w->setVisible(nextVis);
        if (nextVis) {
            w->bringToFront();
            w->moveFromOrToVR();
        }
        lua_pushboolean(L, nextVis);
        return 1;
    }
    lua_pushboolean(L, false);
    return 1;
}

int LGIsVisible(lua_State* L) {
    auto* w = CheckLuiGeeWindow(L, 1);
    lua_pushboolean(L, w && w->isVisible());
    return 1;
}

int LGSetVisible(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const bool vis = (lua_toboolean(L, 2) != 0);
        if (!vis) w->flushPrefs();
        w->setVisible(vis);
        if (vis) {
            w->bringToFront();
            w->moveFromOrToVR();
        }
    }
    return 0;
}

int LGBringToFront(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) w->bringToFront();
    return 0;
}

int LGIsPopped(lua_State* L) {
    auto* w = CheckLuiGeeWindow(L, 1);
    lua_pushboolean(L, w && w->isPopped());
    return 1;
}

int LGIsVR(lua_State* L) {
    auto* w = CheckLuiGeeWindow(L, 1);
    lua_pushboolean(L, w && w->isVR());
    return 1;
}

int LGSetTitle(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const char* t = luaL_optstring(L, 2, "");
        w->setTitle(t);
    }
    return 0;
}

int LGSetPosition(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        int x = static_cast<int>(luaL_checkinteger(L, 2));
        int y = static_cast<int>(luaL_checkinteger(L, 3));
        w->setPosition(x, y);
    }
    return 0;
}

int LGSetGeometry(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        int l = static_cast<int>(luaL_checkinteger(L, 2));
        int t = static_cast<int>(luaL_checkinteger(L, 3));
        int r = static_cast<int>(luaL_checkinteger(L, 4));
        int b = static_cast<int>(luaL_checkinteger(L, 5));
        w->setWindowGeometry(l, t, r, b);
    }
    return 0;
}

int LGGetGeometry(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        int l = 0, t = 0, r = 0, b = 0;
        w->GetCurrentWindowGeometry(l, t, r, b);
        lua_pushinteger(L, l);
        lua_pushinteger(L, t);
        lua_pushinteger(L, r);
        lua_pushinteger(L, b);
        return 4;
    }
    return 0;
}

int LGGetDimensions(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        int l = 0, t = 0, r = 0, b = 0;
        w->GetCurrentWindowGeometry(l, t, r, b);
        lua_pushinteger(L, r - l);
        lua_pushinteger(L, t - b);
        return 2;
    }
    return 0;
}

int LGSetGlass(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const bool on = (lua_toboolean(L, 2) != 0);
        const bool hasOp = (lua_gettop(L) >= 3 && lua_isnumber(L, 3));
        const float op = hasOp ? static_cast<float>(lua_tonumber(L, 3)) : w->getLuiGeeOpacity();
        w->setLuiGeeGlass(on, op, hasOp);
    }
    return 0;
}

int LGGetGlass(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        lua_pushboolean(L, w->getLuiGeeGlassEnabled());
        lua_pushnumber(L, w->getLuiGeeOpacity());
        return 2;
    }
    return 0;
}

int LGSetTheme(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        int idx = 0;
        if (lua_type(L, 2) == LUA_TNUMBER) {
            idx = static_cast<int>(lua_tointeger(L, 2));
        } else if (lua_type(L, 2) == LUA_TSTRING) {
            idx = FWLLuiGeeWindow::parseThemeName(lua_tostring(L, 2));
        }
        w->setLuiGeeTheme(idx);
    }
    return 0;
}

int LGGetTheme(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const int idx = w->getLuiGeeTheme();
        lua_pushinteger(L, idx);
        lua_pushstring(L, FWLLuiGeeWindow::getThemeName(idx));
        return 2;
    }
    return 0;
}

int LGSetZoom(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->setLuiGeeZoom(static_cast<float>(luaL_checknumber(L, 2)));
    }
    return 0;
}

int LGGetZoom(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        lua_pushnumber(L, w->getLuiGeeZoom());
        return 1;
    }
    return 0;
}

int LGFit(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->fitToBaseline();
    }
    return 0;
}

int LGSetCursors(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->setLuiGeeCursors(lua_toboolean(L, 2) != 0);
    }
    return 0;
}

int LGGetCursors(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        lua_pushboolean(L, w->getLuiGeeCursors());
        return 1;
    }
    return 0;
}

int LGGetPref(lua_State* L) {
    auto* w = CheckLuiGeeWindow(L, 1);
    const char* key = luaL_checkstring(L, 2);
    if (!w) {
        if (lua_gettop(L) >= 3) {
            lua_pushvalue(L, 3);
            return 1;
        }
        lua_pushnil(L);
        return 1;
    }
    bool found = false;
    std::string val = w->getCustomPref(key, "", &found);
    if (!found) {
        if (lua_gettop(L) >= 3) {
            lua_pushvalue(L, 3);
            return 1;
        }
        lua_pushnil(L);
        return 1;
    }
    // Coerce cleanly to match the caller's default type (bool / number / string)
    if (lua_gettop(L) >= 3) {
        const int defType = lua_type(L, 3);
        if (defType == LUA_TBOOLEAN) {
            std::string lo = LowerStr(val);
            lua_pushboolean(L, (lo == "1" || lo == "true" || lo == "yes" || lo == "on"));
            return 1;
        }
        if (defType == LUA_TNUMBER) {
            char* endp = nullptr;
            double num = std::strtod(val.c_str(), &endp);
            if (endp != val.c_str()) {
                lua_pushnumber(L, num);
                return 1;
            }
            lua_pushvalue(L, 3);
            return 1;
        }
    }
    lua_pushlstring(L, val.data(), val.size());
    return 1;
}

int LGSetPref(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        const char* key = luaL_checkstring(L, 2);
        std::string val;
        if (lua_type(L, 3) == LUA_TBOOLEAN) {
            val = lua_toboolean(L, 3) ? "1" : "0";
        } else if (lua_type(L, 3) == LUA_TNUMBER) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.12g", lua_tonumber(L, 3));
            val = buf;
        } else if (lua_type(L, 3) == LUA_TSTRING) {
            val = lua_tostring(L, 3);
        }
        w->setCustomPref(key, val);
    }
    return 0;
}

int LGSavePrefs(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->savePrefsNow();
    }
    return 0;
}

int LGDestroy(lua_State* L) {
    if (auto* w = CheckLuiGeeWindow(L, 1)) {
        w->markDestroyedFromLua();
    }
    return 0;
}

int LGMacroDispatch(lua_State* L) {
    const int uid = static_cast<int>(luaL_checkinteger(L, 1));
    const int action = static_cast<int>(luaL_optinteger(L, 2, 0)); // 0=toggle, 1=show, -1=hide
    lua_getglobal(L, kRegistryTableName);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        return 0;
    }
    lua_rawgeti(L, -1, uid);
    if (auto* w = CheckLuiGeeWindow(L, -1)) {
        if (action > 0) {
            w->setVisible(true);
            w->bringToFront();
            w->moveFromOrToVR();
        } else if (action < 0) {
            w->flushPrefs();
            w->setVisible(false);
        } else {
            const bool nextVis = !w->isVisible();
            if (!nextVis) w->flushPrefs();
            w->setVisible(nextVis);
            if (nextVis) {
                w->bringToFront();
                w->moveFromOrToVR();
            }
        }
    }
    lua_pop(L, 2);
    return 0;
}

int LuaCreateLuiGeeWindow(lua_State* L) {
    LuiGeeWindowConfig cfg;
    std::string callerDir, callerStem;
    GetCallerScriptInfo(L, callerDir, callerStem);
    cfg.scriptDir = callerDir;

    const int top = lua_gettop(L);
    int optsIdx = 0;

    // Support flexible calling forms:
    //   1) create_luigee_window(opts_table)
    //   2) create_luigee_window(width, height [, opts_table])
    //   3) create_luigee_window(width, height, x, y [, opts_table])
    //   4) create_luigee_window(title, width, height [, opts_table])
    //   5) create_luigee_window()
    bool explicitSize = false;
    if (top >= 1 && lua_istable(L, 1)) {
        optsIdx = 1;
    } else if (top >= 2 && lua_type(L, 1) == LUA_TNUMBER && lua_type(L, 2) == LUA_TNUMBER) {
        cfg.width  = static_cast<int>(lua_tointeger(L, 1));
        cfg.height = static_cast<int>(lua_tointeger(L, 2));
        explicitSize = true;
        if (top >= 4 && lua_type(L, 3) == LUA_TNUMBER && lua_type(L, 4) == LUA_TNUMBER) {
            cfg.offsetX = static_cast<int>(lua_tointeger(L, 3));
            cfg.offsetY = static_cast<int>(lua_tointeger(L, 4));
            cfg.hasOffsetX = true;
            cfg.hasOffsetY = true;
            if (top >= 5 && lua_istable(L, 5)) optsIdx = 5;
        } else if (top >= 3 && lua_istable(L, 3)) {
            optsIdx = 3;
        }
    } else if (top >= 1 && lua_type(L, 1) == LUA_TSTRING) {
        cfg.title = lua_tostring(L, 1);
        if (top >= 3 && lua_type(L, 2) == LUA_TNUMBER && lua_type(L, 3) == LUA_TNUMBER) {
            cfg.width  = static_cast<int>(lua_tointeger(L, 2));
            cfg.height = static_cast<int>(lua_tointeger(L, 3));
            explicitSize = true;
            if (top >= 4 && lua_istable(L, 4)) optsIdx = 4;
        } else if (top >= 2 && lua_istable(L, 2)) {
            optsIdx = 2;
        }
    }

    std::string optCommand;
    std::string optCommandDesc;
    std::string optMacro;
    bool hasMacroBoolTrue = false;

    if (optsIdx > 0) {
        auto readStr = [&](const char* k1, const char* k2, std::string& dst) {
            lua_getfield(L, optsIdx, k1);
            if (lua_isnil(L, -1) && k2) { lua_pop(L, 1); lua_getfield(L, optsIdx, k2); }
            if (lua_type(L, -1) == LUA_TSTRING) dst = lua_tostring(L, -1);
            lua_pop(L, 1);
        };
        auto readBool = [&](const char* k1, const char* k2, bool& dst) {
            lua_getfield(L, optsIdx, k1);
            if (lua_isnil(L, -1) && k2) { lua_pop(L, 1); lua_getfield(L, optsIdx, k2); }
            if (!lua_isnil(L, -1)) dst = (lua_toboolean(L, -1) != 0);
            lua_pop(L, 1);
        };
        auto readInt = [&](const char* k1, const char* k2, int& dst, bool* wasSet = nullptr) {
            lua_getfield(L, optsIdx, k1);
            if (lua_isnil(L, -1) && k2) { lua_pop(L, 1); lua_getfield(L, optsIdx, k2); }
            if (lua_type(L, -1) == LUA_TNUMBER) {
                dst = static_cast<int>(lua_tointeger(L, -1));
                if (wasSet) *wasSet = true;
            }
            lua_pop(L, 1);
        };
        auto readCallback = [&](const char* k1, const char* k2, int& outRef, std::string& outName) {
            lua_getfield(L, optsIdx, k1);
            if (lua_isnil(L, -1) && k2) { lua_pop(L, 1); lua_getfield(L, optsIdx, k2); }
            if (lua_isfunction(L, -1)) {
                outRef = luaL_ref(L, LUA_REGISTRYINDEX); // pops function
                return;
            }
            if (lua_type(L, -1) == LUA_TSTRING) {
                outName = lua_tostring(L, -1);
            }
            lua_pop(L, 1);
        };

        readStr("id", "prefs_id", cfg.id);
        readStr("title", nullptr, cfg.title);

        std::string chromeStr;
        readStr("chrome", "style", chromeStr);
        if (!chromeStr.empty()) {
            std::string lo = LowerStr(chromeStr);
            if (lo == "widget" || lo == "compact" || lo == "tight") {
                cfg.chromeStyle = LuiGeeChromeStyle::Widget;
            } else {
                cfg.chromeStyle = LuiGeeChromeStyle::Panel;
            }
        }

        if (!explicitSize) {
            cfg.width  = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 320 : 740;
            cfg.height = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 260 : 420;
        }
        readInt("width", "w", cfg.width);
        readInt("height", "h", cfg.height);
        readInt("min_width", "minWidth", cfg.minWidth);
        readInt("min_height", "minHeight", cfg.minHeight);
        readInt("x", "offset_x", cfg.offsetX, &cfg.hasOffsetX);
        readInt("y", "offset_y", cfg.offsetY, &cfg.hasOffsetY);

        std::string placeStr;
        readStr("placement", "position", placeStr);
        if (placeStr.empty()) {
            readStr("anchor", nullptr, placeStr);
        }
        if (!placeStr.empty()) {
            cfg.placement = ParsePlacement(placeStr);
        }

        readBool("resizable", nullptr, cfg.resizable);
        readBool("adaptive_collapse", "collapse", cfg.adaptiveCollapse);
        readBool("visible", nullptr, cfg.visible);
        readBool("persist", "save_prefs", cfg.persist);
        readBool("destroy_on_close", nullptr, cfg.destroyOnClose);
        readBool("scale_on_zoom", nullptr, cfg.scaleOnZoom);
        readBool("fit", "fit_button", cfg.enableFit);
        readBool("cursor_toggle", "cursors_control", cfg.enableCursorToggle);

        lua_getfield(L, optsIdx, "cursors");
        if (!lua_isnil(L, -1)) {
            cfg.hasInitialCursors = true;
            cfg.initialCursors = (lua_toboolean(L, -1) != 0);
        }
        lua_pop(L, 1);

        // Theme (bool false disables picker; string/int sets initial preset)
        lua_getfield(L, optsIdx, "theme");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            cfg.enableTheme = (lua_toboolean(L, -1) != 0);
        } else if (lua_type(L, -1) == LUA_TSTRING) {
            cfg.initialTheme = FWLLuiGeeWindow::parseThemeName(lua_tostring(L, -1));
        } else if (lua_type(L, -1) == LUA_TNUMBER) {
            cfg.initialTheme = std::clamp(static_cast<int>(lua_tointeger(L, -1)), 0, 4);
        }
        lua_pop(L, 1);

        // Glass (bool sets first-run glass on/off; glass_controls=false hides UI)
        readBool("glass", "transparent", cfg.initialGlass);
        readBool("glass_controls", "enable_glass", cfg.enableGlass);

        lua_getfield(L, optsIdx, "opacity");
        if (lua_type(L, -1) == LUA_TNUMBER) {
            cfg.initialOpacity = ClampOpacityValue(static_cast<float>(lua_tonumber(L, -1)));
        }
        lua_pop(L, 1);

        // Per-window Zoom bounds (like ABC's _minFontRatio / _maxFontRatio; defaults 0.75..2.00)
        auto readNum = [&](const char* k1, const char* k2, float& dst) -> bool {
            lua_getfield(L, optsIdx, k1);
            if (lua_isnil(L, -1) && k2) { lua_pop(L, 1); lua_getfield(L, optsIdx, k2); }
            bool ok = false;
            if (lua_type(L, -1) == LUA_TNUMBER) {
                dst = static_cast<float>(lua_tonumber(L, -1));
                ok = true;
            }
            lua_pop(L, 1);
            return ok;
        };
        float rawMinZ = cfg.minZoom, rawMaxZ = cfg.maxZoom;
        if (readNum("min_zoom", "minZoom", rawMinZ)) {
            cfg.minZoom = NormalizeZoomBound(rawMinZ, 0.25f, 1.00f);
        }
        if (readNum("max_zoom", "maxZoom", rawMaxZ)) {
            cfg.maxZoom = NormalizeZoomBound(rawMaxZ, 1.00f, 4.00f);
        }
        if (cfg.maxZoom < cfg.minZoom) {
            cfg.maxZoom = cfg.minZoom;
        }

        // Zoom (bool false disables zoom; number sets initial zoom factor)
        lua_getfield(L, optsIdx, "zoom");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            cfg.enableZoom = (lua_toboolean(L, -1) != 0);
        } else if (lua_type(L, -1) == LUA_TNUMBER) {
            cfg.enableZoom = true;
            cfg.initialZoom = ClampZoomValue(static_cast<float>(lua_tonumber(L, -1)), cfg.minZoom, cfg.maxZoom);
        }
        lua_pop(L, 1);

        readCallback("on_build", "build", cfg.onBuildRef, cfg.onBuildName);
        readCallback("on_footer", "footer", cfg.onFooterRef, cfg.onFooterName);
        readCallback("on_close", "close", cfg.onCloseRef, cfg.onCloseName);

        readStr("command", nullptr, optCommand);
        readStr("command_desc", "command_description", optCommandDesc);

        lua_getfield(L, optsIdx, "macro");
        if (lua_type(L, -1) == LUA_TSTRING) {
            optMacro = lua_tostring(L, -1);
        } else if (lua_type(L, -1) == LUA_TBOOLEAN && lua_toboolean(L, -1) != 0) {
            hasMacroBoolTrue = true;
        }
        lua_pop(L, 1);
    }

    // Smart auto-population of title & id from caller's .lua script filename!
    if (cfg.title.empty()) {
        cfg.title = !callerStem.empty() ? PrettifyScriptStem(callerStem) : "LuiGee Window";
    }
    if (cfg.id.empty()) {
        cfg.id = SanitizeSlug(!callerStem.empty() ? callerStem : cfg.title);
    } else {
        cfg.id = SanitizeSlug(cfg.id);
    }
    if (hasMacroBoolTrue && optMacro.empty()) {
        optMacro = cfg.title;
    }

    std::shared_ptr<FWLLuiGeeWindow> wnd;
    try {
        ScopedRestoreImGuiCtx ctxGuard;
        wnd = std::make_shared<FWLLuiGeeWindow>(cfg);
    } catch (const std::exception& e) {
        if (cfg.onBuildRef != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, cfg.onBuildRef);
        if (cfg.onFooterRef != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, cfg.onFooterRef);
        if (cfg.onCloseRef != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, cfg.onCloseRef);
        flywithlua::logMsg(logToDevCon, std::string("FlyWithLua Error creating LuiGee window: ") + e.what());
        lua_pushnil(L);
        return 1;
    }

    RegisterManagedFloatingWindow(wnd);

    // Construct Lua handle proxy table with LuiGeeWindowMT metatable
    lua_newtable(L);
    lua_pushlightuserdata(L, static_cast<FloatingWindow*>(wnd.get()));
    lua_setfield(L, -2, "_ptr");
    lua_pushstring(L, wnd->getWindowIdSlug().c_str());
    lua_setfield(L, -2, "id");
    luaL_getmetatable(L, kLuiGeeWindowMT);
    lua_setmetatable(L, -2);

    // Keep registry reference to the handle table so callbacks receive the exact same table object
    lua_pushvalue(L, -1);
    wnd->setLuaHandleRef(luaL_ref(L, LUA_REGISTRYINDEX), L);

    // Store in internal dispatch table & optionally auto-register command / macro
    const int uid = sNextUid++;
    if (!optCommand.empty() || !optMacro.empty()) {
        lua_getglobal(L, kRegistryTableName);
        if (!lua_istable(L, -1)) {
            lua_pop(L, 1);
            lua_newtable(L);
            lua_pushvalue(L, -1);
            lua_setglobal(L, kRegistryTableName);
        }
        lua_pushvalue(L, -2); // handle table
        lua_rawseti(L, -2, uid);
        lua_pop(L, 1); // pop registry table

        char toggleExpr[96];
        std::snprintf(toggleExpr, sizeof(toggleExpr), "%s(%d, 0)", kMacroDispatchName, uid);

        if (!optCommand.empty()) {
            lua_getglobal(L, "create_command");
            if (lua_isfunction(L, -1)) {
                std::string desc = optCommandDesc.empty() ? ("Toggle " + cfg.title) : optCommandDesc;
                lua_pushstring(L, optCommand.c_str());
                lua_pushstring(L, desc.c_str());
                lua_pushstring(L, toggleExpr);
                lua_pushstring(L, "");
                lua_pushstring(L, "");
                if (lua_pcall(L, 5, 0, 0) != 0) {
                    lua_pop(L, 1);
                }
            } else {
                lua_pop(L, 1);
            }
        }

        if (!optMacro.empty()) {
            lua_getglobal(L, "add_macro");
            if (lua_isfunction(L, -1)) {
                if (!optCommand.empty()) {
                    std::string cmdExpr = "command_once('" + optCommand + "')";
                    lua_pushstring(L, optMacro.c_str());
                    lua_pushstring(L, cmdExpr.c_str());
                    if (lua_pcall(L, 2, 0, 0) != 0) {
                        lua_pop(L, 1);
                    }
                } else {
                    char showExpr[96], hideExpr[96];
                    std::snprintf(showExpr, sizeof(showExpr), "%s(%d, 1)", kMacroDispatchName, uid);
                    std::snprintf(hideExpr, sizeof(hideExpr), "%s(%d, -1)", kMacroDispatchName, uid);
                    lua_pushstring(L, optMacro.c_str());
                    lua_pushstring(L, showExpr);
                    lua_pushstring(L, hideExpr);
                    lua_pushstring(L, cfg.visible ? "activate" : "deactivate");
                    if (lua_pcall(L, 4, 0, 0) != 0) {
                        lua_pop(L, 1);
                    }
                }
            } else {
                lua_pop(L, 1);
            }
        }
    }

    return 1; // return Lua handle table
}

} // namespace

FloatingWindow* UnwrapFloatingWindowFromLua(lua_State* L, int index) {
    if (lua_islightuserdata(L, index)) {
        return GetValidFloatingWindow(lua_touserdata(L, index));
    }
    if (lua_istable(L, index)) {
        lua_getfield(L, index, "_ptr");
        void* p = lua_islightuserdata(L, -1) ? lua_touserdata(L, -1) : nullptr;
        lua_pop(L, 1);
        return p ? GetValidFloatingWindow(p) : nullptr;
    }
    return nullptr;
}

void RegisterLuiGeeWindowAPI(lua_State* L) {
    sCascadeCounter = 0;
    sNextUid = 1;

    // Create shared metatable for LuiGeeWindow handles
    if (luaL_newmetatable(L, kLuiGeeWindowMT)) {
        lua_newtable(L);
        static const luaL_Reg kMethods[] = {
            {"show",           LGShow},
            {"hide",           LGHide},
            {"toggle",         LGToggle},
            {"is_visible",     LGIsVisible},
            {"set_visible",    LGSetVisible},
            {"bring_to_front", LGBringToFront},
            {"is_popped",      LGIsPopped},
            {"is_vr",          LGIsVR},
            {"set_title",      LGSetTitle},
            {"set_position",   LGSetPosition},
            {"set_geometry",   LGSetGeometry},
            {"get_geometry",   LGGetGeometry},
            {"get_dimensions", LGGetDimensions},
            {"set_glass",      LGSetGlass},
            {"get_glass",      LGGetGlass},
            {"set_theme",      LGSetTheme},
            {"get_theme",      LGGetTheme},
            {"set_zoom",       LGSetZoom},
            {"get_zoom",       LGGetZoom},
            {"fit",            LGFit},
            {"set_cursors",    LGSetCursors},
            {"get_cursors",    LGGetCursors},
            {"get_pref",       LGGetPref},
            {"set_pref",       LGSetPref},
            {"save_prefs",     LGSavePrefs},
            {"destroy",        LGDestroy},
            {nullptr,          nullptr}
        };
        for (const luaL_Reg* m = kMethods; m->name != nullptr; ++m) {
            lua_pushcfunction(L, m->func);
            lua_setfield(L, -2, m->name);
        }
        lua_setfield(L, -2, "__index");
    }
    lua_pop(L, 1);

    // Internal dispatch helper for auto-registered commands & macros
    lua_register(L, kMacroDispatchName, LGMacroDispatch);

    // Primary global API + clean legacy-pattern alias
    lua_register(L, "create_luigee_window", LuaCreateLuiGeeWindow);
    lua_register(L, "luigee_wnd_create", LuaCreateLuiGeeWindow);

    // Namespaced aliases inside `imgui` table
    lua_getglobal(L, "imgui");
    if (lua_istable(L, -1)) {
        lua_pushcfunction(L, LuaCreateLuiGeeWindow); lua_setfield(L, -2, "CreateWindow");
        lua_pushcfunction(L, LuaCreateLuiGeeWindow); lua_setfield(L, -2, "create_window");
    }
    lua_pop(L, 1);
}

void DeinitLuiGeeWindows(lua_State* L) {
    for (FWLLuiGeeWindow* w : sLiveLuiGeeWindows) {
        if (w) {
            w->flushPrefs();
            w->releaseLuaRefs(L);
        }
    }
}

} // namespace flwnd
