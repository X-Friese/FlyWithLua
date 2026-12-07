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
    const int minW = (cfg.minWidth > 0) ? cfg.minWidth : (cfg.chromeStyle == LuiGeeChromeStyle::Widget ? 220 : 380);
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
      mWasVisibleLastTick(cfg.visible),
      mThemeIdx(std::clamp(cfg.initialTheme, 0, 4)),
      mGlassOn(cfg.initialGlass),
      mOpacity(ClampOpacityValue(cfg.initialOpacity)),
      mContentZoom(ClampZoomValue(cfg.initialZoom, cfg.minZoom, cfg.maxZoom)),
      mCommittedZoom(1.0f),
      mCursorsEnabled(cfg.hasInitialCursors ? cfg.initialCursors : (flywithlua::imgui_mouse_cursors != 0)),
      mOriginalWidth((std::max)(160, cfg.width)),
      mOriginalHeight((std::max)(100, cfg.height)),
      mBaseWidth((std::max)(160, cfg.width)),
      mBaseHeight((std::max)(100, cfg.height))
{
    sLiveLuiGeeWindows.push_back(this);

    ImGui::GetIO().IniFilename = nullptr;
    setTitle(cfg.title.c_str());
    setScrollingAllowed(false);
    if (!cfg.scriptDir.empty()) {
        setAutoMarkdownBaseDir(cfg.scriptDir);
    }

    // Resizing limits: allow full minZoom..maxZoom scaling cleanly even for fixed-aspect (resizable=false) windows!
    const float minFactor = (std::min)(0.70f, mConfig.minZoom);
    const int defaultMinW = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 200 : 340;
    const int defaultMinH = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 100 : 200;
    int minW = (cfg.minWidth > 0) ? cfg.minWidth : (std::min)(defaultMinW, static_cast<int>(cfg.width * minFactor));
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
            mThemeIdx = parseThemeName(itTheme->second);
        }
        auto itGlass = mPrefs.find("Glass");
        if (itGlass != mPrefs.end() && !itGlass->second.empty()) {
            mGlassOn = (std::atoi(itGlass->second.c_str()) != 0);
        }
        auto itOp = mPrefs.find("Opacity");
        if (itOp != mPrefs.end() && !itOp->second.empty()) {
            int pct = std::atoi(itOp->second.c_str());
            if (pct >= 10 && pct <= 100) {
                mOpacity = static_cast<float>(pct) / 100.0f;
            }
        }
        auto itZoom = mPrefs.find("Zoom");
        if (itZoom != mPrefs.end() && !itZoom->second.empty() && mConfig.enableZoom) {
            const int minPct = static_cast<int>(std::round(mConfig.minZoom * 100.0f));
            const int maxPct = static_cast<int>(std::round(mConfig.maxZoom * 100.0f));
            int pct = std::atoi(itZoom->second.c_str());
            if (pct >= minPct && pct <= maxPct) {
                mContentZoom = ClampZoomValue(static_cast<float>(pct) / 100.0f, mConfig.minZoom, mConfig.maxZoom);
            }
        }
        auto itCursors = mPrefs.find("Cursors");
        if (itCursors != mPrefs.end() && !itCursors->second.empty()) {
            mCursorsEnabled = (std::atoi(itCursors->second.c_str()) != 0);
        }
    }
    setImguiCursorHandling(mCursorsEnabled);

    if (hadSavedRect && mConfig.resizable) {
        // Saved rect on a user-resizable window already reflects the saved zoom level.
        // Recover the exact 1.0x baseline dimensions so zooming back to 100% has zero drift.
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        const int curW = r - l;
        const int curH = t - b;
        const int estChromeW = (mConfig.chromeStyle == LuiGeeChromeStyle::Widget) ? 34 : 34;
        const int estChromeH = (mConfig.chromeStyle == LuiGeeChromeStyle::Widget) ? 40 : 76;
        if (curW > estChromeW && curH > estChromeH && mContentZoom > 0.05f) {
            mBaseWidth  = estChromeW + static_cast<int>(std::round(static_cast<float>(curW - estChromeW) / mContentZoom));
            mBaseHeight = estChromeH + static_cast<int>(std::round(static_cast<float>(curH - estChromeH) / mContentZoom));
        }
        mCommittedZoom = mContentZoom;
    } else if (mConfig.enableZoom && mConfig.scaleOnZoom && std::fabs(mContentZoom - 1.0f) > 0.005f) {
        // Fresh window or fixed-aspect (resizable=false) widget: scale from exact 1.0x baseline once chrome is measured.
        mCommittedZoom = 1.0f;
        mNeedInitialZoomScale = true;
    } else {
        mCommittedZoom = mContentZoom;
    }
    SetBaselineWindowSize(mBaseWidth, mBaseHeight);

    if (IsInsideSim()) {
        GetWindowGeometry(mLastPersistedL, mLastPersistedT, mLastPersistedR, mLastPersistedB);
        mLastFrameWinW = mLastPersistedR - mLastPersistedL;
        mLastFrameWinH = mLastPersistedT - mLastPersistedB;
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
    mPrefs["Theme"] = getThemeName(mThemeIdx);
    mPrefs["Glass"] = mGlassOn ? "1" : "0";
    mPrefs["Opacity"] = std::to_string(static_cast<int>(std::round(mOpacity * 100.0f)));
    mPrefs["Zoom"] = std::to_string(static_cast<int>(std::round(mContentZoom * 100.0f)));
    mPrefs["Cursors"] = mCursorsEnabled ? "1" : "0";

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
    mThemeIdx = std::clamp(idx, 0, 4);
    mThemeApplied = false;
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::setLuiGeeGlass(bool enabled, float opacity, bool hasOpacity) {
    const bool wasGlass = mGlassOn;
    mGlassOn = enabled;
    if (hasOpacity) {
        mOpacity = ClampOpacityValue(opacity);
    } else if (!wasGlass && enabled) {
        // Re-entering Glass from Opaque clamps into 85%-95% readability band
        if (mOpacity < 0.85f) mOpacity = 0.85f;
        if (mOpacity > 0.95f) mOpacity = 0.95f;
    }
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::setLuiGeeZoom(float zoom) {
    if (!mConfig.enableZoom) return;
    const float nextZ = ClampZoomValue(zoom, mConfig.minZoom, mConfig.maxZoom);
    if (std::fabs(nextZ - 1.0f) > 0.005f) {
        mPriorNonDefaultZoom = nextZ;
        mHasPriorZoom = true;
    }
    mContentZoom = nextZ;
    mHasPriorFitGeom = false;
    mPrefsDirty = true;
    savePrefsNow();
}

bool FWLLuiGeeWindow::isAtFittedBaseline() const {
    return std::abs(mBaseWidth - mOriginalWidth) <= 3 &&
           std::abs(mBaseHeight - mOriginalHeight) <= 3;
}

void FWLLuiGeeWindow::fitToBaseline() {
    if (mHasPriorFitGeom) {
        // Second click on [Fit]: restore exact prior position + dimensions!
        mBaseWidth  = mPriorFitBaseW;
        mBaseHeight = mPriorFitBaseH;
        SetBaselineWindowSize(mBaseWidth, mBaseHeight);
        if (IsInsideSim() && mPriorFitR > mPriorFitL + 60 && mPriorFitT > mPriorFitB + 40) {
            SetWindowGeometry(mPriorFitL, mPriorFitT, mPriorFitR, mPriorFitB);
            mLastFrameWinW = mPriorFitR - mPriorFitL;
            mLastFrameWinH = mPriorFitT - mPriorFitB;
        } else {
            SetUnscaledChrome(mLastMeasuredChromeW, mLastMeasuredChromeH);
            ResizeToScale(mContentZoom, 1.0f);
        }
        mHasPriorFitGeom = false;
        mCommittedZoom = mContentZoom;
        mNeedInitialZoomScale = false;
        trackGeometryForPersistence();
        mPrefsDirty = true;
        savePrefsNow();
        return;
    }

    int prevL = 0, prevT = 0, prevR = 0, prevB = 0;
    const bool hadSimGeom = IsInsideSim();
    if (hadSimGeom) {
        GetWindowGeometry(prevL, prevT, prevR, prevB);
    }
    const int prevBaseW = mBaseWidth;
    const int prevBaseH = mBaseHeight;

    mBaseWidth  = mOriginalWidth;
    mBaseHeight = mOriginalHeight;
    SetUnscaledChrome(mLastMeasuredChromeW, mLastMeasuredChromeH);
    SetBaselineWindowSize(mBaseWidth, mBaseHeight);
    ResizeToScale(mContentZoom, 1.0f);
    mCommittedZoom = mContentZoom;
    mNeedInitialZoomScale = false;
    if (IsInsideSim()) {
        int newL = 0, newT = 0, newR = 0, newB = 0;
        GetWindowGeometry(newL, newT, newR, newB);
        mLastFrameWinW = newR - newL;
        mLastFrameWinH = newT - newB;
        if (hadSimGeom &&
            (std::abs(newL - prevL) > 2 || std::abs(newT - prevT) > 2 ||
             std::abs(newR - prevR) > 2 || std::abs(newB - prevB) > 2)) {
            mPriorFitL = prevL;
            mPriorFitT = prevT;
            mPriorFitR = prevR;
            mPriorFitB = prevB;
            mPriorFitBaseW = prevBaseW;
            mPriorFitBaseH = prevBaseH;
            mHasPriorFitGeom = true;
        }
    }
    trackGeometryForPersistence();
    mPrefsDirty = true;
    savePrefsNow();
}

void FWLLuiGeeWindow::setLuiGeeCursors(bool enabled) {
    mCursorsEnabled = enabled;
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
    switch (mThemeIdx) {
        case 0: ImGui::StyleColorsCharcoal(); break;
        case 1: ImGui::StyleColorsRusty(); break;
        case 2: ImGui::StyleColorsDark(); break;
        case 3: ImGui::StyleColorsClassic(); break;
        case 4: ImGui::StyleColorsPaperLight(); break;
        default: ImGui::StyleColorsCharcoal(); break;
    }
    ImGuiStyle& st = ImGui::GetStyle();
    mBaseWindowAlpha = st.Colors[ImGuiCol_WindowBg].w;
    mBaseChildAlpha  = st.Colors[ImGuiCol_ChildBg].w;
    mThemeApplied = true;
    applyGlassAlphaToCurrentContext();
}

void FWLLuiGeeWindow::applyGlassAlphaToCurrentContext() {
    ImGuiStyle& st = ImGui::GetStyle();
    const float a = ClampOpacityValue(mOpacity);
    st.Colors[ImGuiCol_WindowBg].w = a;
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

    if (!mThemeApplied) {
        applyThemeToCurrentContext();
    } else {
        applyGlassAlphaToCurrentContext();
    }

    ImGuiStyle& st = ImGui::GetStyle();
    if (GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable) {
        st.WindowPadding = IsInsideSim() ? ImVec2(17.0f, 10.0f) : ImVec2(8.0f, 8.0f);
    } else {
        st.WindowPadding = ImVec2(8.0f, 8.0f);
    }

    return static_cast<ImGuiWindowFlags_>(ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void FWLLuiGeeWindow::drawGearIcon(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col) const {
    const float bw = bMax.x - bMin.x;
    const float bh = bMax.y - bMin.y;
    const float sz = (std::min)(bw, bh) * 0.72f;
    const float ix = bMin.x + (bw - sz) * 0.5f;
    const float iy = bMin.y + (bh - sz) * 0.5f;
    ImGui::DrawVectorIcon(dl, ImVec2(ix, iy), sz, col, "gear");
}

void FWLLuiGeeWindow::drawCursorGlyph(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col, bool filled) const {
    const float bw = bMax.x - bMin.x;
    const float bh = bMax.y - bMin.y;
    const float sz = (std::min)(bw, bh) * 0.68f;
    const float r  = sz * 0.5f;
    const float sw = (std::max)(1.25f, sz * 0.11f);
    const ImVec2 c(0.5f * (bMin.x + bMax.x), 0.5f * (bMin.y + bMax.y));
    const ImVec2 poly[7] = {
        ImVec2(c.x - r * 0.52f, c.y - r * 0.78f),
        ImVec2(c.x - r * 0.52f, c.y + r * 0.54f),
        ImVec2(c.x - r * 0.16f, c.y + r * 0.22f),
        ImVec2(c.x + r * 0.08f, c.y + r * 0.78f),
        ImVec2(c.x + r * 0.30f, c.y + r * 0.68f),
        ImVec2(c.x + r * 0.06f, c.y + r * 0.14f),
        ImVec2(c.x + r * 0.48f, c.y + r * 0.14f)
    };
    if (filled) {
        dl->AddTriangleFilled(poly[0], poly[1], poly[6], col);
        const ImVec2 stem[4] = { poly[2], poly[3], poly[4], poly[5] };
        dl->AddConvexPolyFilled(stem, 4, col);
    } else {
        dl->AddPolyline(poly, 7, col, ImDrawFlags_Closed, sw);
    }
}

void FWLLuiGeeWindow::renderFitButton(float btnH) {
    const bool canRestore = mHasPriorFitGeom;
    const bool alreadyFitted = !canRestore && isAtFittedBaseline();
    if (alreadyFitted) {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.42f);
    }
    const bool clicked = ImGui::ButtonLink("Fit##LGFit", ImVec2(32.0f, btnH));
    if (alreadyFitted) {
        ImGui::PopStyleVar();
    }
    if (clicked && !alreadyFitted) {
        fitToBaseline();
    }
    if (canRestore) {
        ImGui::TimedTooltip::TextMD(
            "**Restore Prior Geometry (`%dx%d`)**\n\nClick again to undo Fit and restore previous size and position.",
            mPriorFitR - mPriorFitL,
            mPriorFitT - mPriorFitB);
    } else if (alreadyFitted) {
        ImGui::TimedTooltip::TextMD(
            "**Fit Window to Baseline**\n\nAlready fitted to baseline at **%d%%** zoom.",
            static_cast<int>(std::round(mContentZoom * 100.0f)));
    } else {
        ImGui::TimedTooltip::TextMD(
            "**Fit Window to Baseline**\n\nRestores original aspect ratio at **%d%%** zoom (click again to undo).",
            static_cast<int>(std::round(mContentZoom * 100.0f)));
    }
}

void FWLLuiGeeWindow::renderCursorToggleButton(float btnW, float btnH, bool isLightBg) {
    const bool wasDisabled = !mCursorsEnabled;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
    if (wasDisabled) {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.58f);
    }
    if (ImGui::ButtonLink("##LGCursorToggle", ImVec2(btnW, btnH))) {
        setLuiGeeCursors(!mCursorsEnabled);
    }
    const bool hov = ImGui::IsItemHovered();
    const ImU32 col = hov
        ? IM_COL32(255, 255, 255, 255)
        : (isLightBg ? IM_COL32(36, 40, 48, 235) : IM_COL32(228, 232, 240, 235));
    drawCursorGlyph(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), col, mCursorsEnabled);
    if (wasDisabled) {
        ImGui::PopStyleVar();
    }
    ImGui::PopStyleVar();
    ImGui::TimedTooltip::TextMD(
        mCursorsEnabled
            ? "**Dynamic Cursors:** <pill color=#2ecc71>ACTIVE</pill>\n\nClick to switch to standard OS arrow cursor."
            : "**Dynamic Cursors:** <pill color=#7f8c8d>DISABLED</pill>\n\nClick to enable contextual hand & resize cursors.");
}

void FWLLuiGeeWindow::drawPopGlyph(ImDrawList* dl, const ImVec2& bMin, const ImVec2& bMax, ImU32 col, bool isDockIn) const {
    const float bw = bMax.x - bMin.x;
    const float bh = bMax.y - bMin.y;
    if (isDockIn) {
        const float cx = 0.5f * (bMin.x + bMax.x);
        const float cy = 0.5f * (bMin.y + bMax.y);
        const float s = (std::min)(bw, bh) * 0.32f;
        dl->AddRect(ImVec2(cx - s * 1.05f, cy - s * 1.05f), ImVec2(cx + s * 1.05f, cy + s * 1.05f), col, 1.0f, 1.25f, ImDrawFlags_None);
        dl->AddLine(ImVec2(cx + s * 0.65f, cy - s * 0.65f), ImVec2(cx - s * 0.45f, cy + s * 0.45f), col, 1.4f);
        dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx + s * 0.20f, cy + s * 0.45f), col, 1.4f);
        dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx - s * 0.45f, cy - s * 0.20f), col, 1.4f);
    } else {
        const float iconSz = (std::min)(bw, bh) * 0.60f;
        const float x0 = bMin.x + (bw - iconSz) * 0.5f;
        const float y0 = bMin.y + (bh - iconSz) * 0.5f;
        const float x1 = x0 + iconSz;
        const float y1 = y0 + iconSz;
        dl->AddRect(ImVec2(x0, y0 + iconSz * 0.25f), ImVec2(x1 - iconSz * 0.25f, y1), col, 1.0f, 1.4f, ImDrawFlags_None);
        dl->AddRectFilled(ImVec2(x0 + iconSz * 0.35f, y0), ImVec2(x1, y1 - iconSz * 0.35f), ImGui::GetColorU32(ImGuiCol_WindowBg), 1.0f);
        dl->AddRect(ImVec2(x0 + iconSz * 0.35f, y0), ImVec2(x1, y1 - iconSz * 0.35f), col, 1.0f, 1.4f, ImDrawFlags_None);
    }
}

void FWLLuiGeeWindow::renderZoomSuite(bool compact) {
    if (!mConfig.enableZoom) return;
    ImGui::PushID("##LGZoom");
    const float btnH = ImGui::GetFrameHeight();
    const float btnW = btnH;
    const float sliderW = compact ? 64.0f : 66.0f;
    const int minPct = static_cast<int>(std::round(mConfig.minZoom * 100.0f));
    const int maxPct = static_cast<int>(std::round(mConfig.maxZoom * 100.0f));
    int zoomPct = static_cast<int>(std::round(mContentZoom * 100.0f));
    int nextPct = zoomPct;

    const double now = ImGui::GetTime();
    auto stepZoom = [&](int delta) {
        nextPct = std::clamp(zoomPct + delta, minPct, maxPct);
        mLastZoomRepeatTime = now;
    };

    const bool atMin = (zoomPct <= minPct);
    if (atMin) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.40f);
    if (ImGui::ButtonLink("-##zdec", ImVec2(btnW, btnH)) && !atMin) {
        stepZoom(-5);
    }
    if (ImGui::IsItemActive() && !atMin && (now - mLastZoomRepeatTime) >= 0.14 && ImGui::IsMouseDragging(0, 0.0f) == false) {
        // Allow gentle hold-repeat after initial press
        if (ImGui::GetIO().MouseDownDuration[0] > 0.35f) {
            stepZoom(-5);
        }
    }
    if (atMin) ImGui::PopStyleVar();
    ImGui::TimedTooltip::TextMD("**Zoom Out (`-5%%`)**  (`%d%%..%d%%`)", minPct, maxPct);

    ImGui::SameLine(0.0f, 2.0f);
    ImGui::SetNextItemWidth(sliderW);
    int sliderPct = nextPct;
    if (ImGui::MouseWheelSlider("##zslider", &sliderPct, minPct, maxPct, "%d%%", 0, 5.0f)) {
        nextPct = std::clamp(sliderPct, minPct, maxPct);
    }
    mZoomSliderDragging = ImGui::IsItemActive();
    ImGui::TimedTooltip::TextMD(
        "**Window Zoom (`%d%%`)**\n\n"
        "Scroll wheel or drag to scale content from `%d%%` to `%d%%`%s.",
        nextPct,
        minPct,
        maxPct,
        mConfig.scaleOnZoom ? " (window scales proportionally on release)" : "");

    ImGui::SameLine(0.0f, 2.0f);
    const bool atMax = (zoomPct >= maxPct);
    if (atMax) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.40f);
    if (ImGui::ButtonLink("+##zinc", ImVec2(btnW, btnH)) && !atMax) {
        stepZoom(5);
    }
    if (atMax) ImGui::PopStyleVar();
    ImGui::TimedTooltip::TextMD("**Zoom In (`+5%%`)**  (`%d%%..%d%%`)", minPct, maxPct);

    ImGui::SameLine(0.0f, 3.0f);
    const bool at100 = (zoomPct == 100);
    const bool canRestore = (at100 && mHasPriorZoom && std::fabs(mPriorNonDefaultZoom - 1.0f) > 0.005f);
    const bool resetInert = (at100 && !canRestore);
    if (resetInert) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.38f);
    const bool resetClicked = ImGui::ButtonIcon("##zrst", canRestore ? "redo" : "undo", ImVec2(btnW, btnH));
    if (resetInert) ImGui::PopStyleVar();
    if (resetClicked && !resetInert) {
        if (!at100) {
            mPriorNonDefaultZoom = mContentZoom;
            mHasPriorZoom = true;
            nextPct = 100;
        } else if (canRestore) {
            nextPct = static_cast<int>(std::round(mPriorNonDefaultZoom * 100.0f));
        }
    }
    if (!at100) {
        ImGui::TimedTooltip::TextMD("**Reset Zoom to `100%%`**\n\nClick again to restore `%d%%`.", zoomPct);
    } else if (canRestore) {
        ImGui::TimedTooltip::TextMD("**Restore Prior Zoom (`%d%%`)**", static_cast<int>(std::round(mPriorNonDefaultZoom * 100.0f)));
    } else {
        ImGui::TimedTooltip::TextMD("**Reset Zoom (`100%%`)**\n\nCurrently at default `100%%`.");
    }

    if (nextPct != zoomPct) {
        const float newZ = ClampZoomValue(static_cast<float>(nextPct) / 100.0f, mConfig.minZoom, mConfig.maxZoom);
        if (nextPct != 100) {
            mPriorNonDefaultZoom = newZ;
            mHasPriorZoom = true;
        }
        mContentZoom = newZ;
        mHasPriorFitGeom = false;
        if (IsInVR()) {
            // VR windows always center-resize in XPLM (no position args in XPLMSetWindowGeometryVR).
            // Debounce wheel/thumbstick and repeat-click geometry resize by ~0.55s (safely above our
            // 0.32s VR wheel repeat interval) so the Configurator and Top-Left Zoom bar stay 100%
            // stationary while rolling zoom (slider drag still commits immediately on release).
            mVrZoomDebounceUntil = mZoomSliderDragging ? -1.0 : (ImGui::GetTime() + 0.55);
        }
        mPrefsDirty = true;
        savePrefsNow();
    }
    ImGui::PopID();
}

void FWLLuiGeeWindow::renderAppearanceControls(bool verticalPopover, bool isLightBg) {
    static const char* const kThemes[5] = {
        "Charcoal", "Rusty", "Dark", "Classic", "Paper Light"
    };

    const bool supportsTransparency = IsSelfDecorated() && !IsPoppedOut();
    const bool liveGlass = supportsTransparency && mGlassOn;
    const float popColX = 62.0f;
    const float popCtrlW = 136.0f;

    if (verticalPopover && mConfig.enableZoom) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Zoom");
        ImGui::SameLine(popColX);
        renderZoomSuite(true);
    }

    if (mConfig.enableTheme) {
        if (verticalPopover) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Theme");
            ImGui::SameLine(popColX);
            ImGui::SetNextItemWidth(popCtrlW);
        } else {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Theme:");
            ImGui::SameLine(0.0f, 4.0f);
            ImGui::SetNextItemWidth(104.0f);
        }
        int idx = mThemeIdx;
        if (ImGui::MouseWheelCombo("##LGTheme", &idx, kThemes, 5, -1, true)) {
            setLuiGeeTheme(idx);
            if (verticalPopover) {
                // Defer applyThemeToCurrentContext() until AFTER PopStyleColor(ImGuiCol_PopupBg)
                // closes the Configurator popover scope, so PopStyleColor never restores the old
                // dark theme's PopupBg over Paper Light's white PopupBg!
                mPendingThemeApply = true;
            } else {
                applyThemeToCurrentContext();
            }
        }
        ImGui::TimedTooltip::TextMD(
            "**Theme Preset (`%s`)**\n\nHover and scroll the mouse wheel to cycle all 5 LuiGee themes.",
            kThemes[mThemeIdx]);
    }

    if (mConfig.enableGlass) {
        if (verticalPopover) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Mode");
            ImGui::SameLine(popColX);
        } else if (mConfig.enableTheme) {
            ImGui::SameLine(0.0f, 10.0f);
        }

        if (!supportsTransparency) {
            bool displayGlassOff = false;
            ImGui::BeginDisabled(true);
            ImGui::ToggleButton("Glass##LGGlass", &displayGlassOff);
            ImGui::EndDisabled();
            ImGui::TimedTooltip::TextMD(
                "**Glass Backdrop (Unavailable While Popped Out)**\n\n"
                "Popped-out OS windows are always 100%% opaque so **Saturation** stays crisp with 0%% see-through. Your saved Glass preference (**%s**) is preserved and restores when docked back in-sim.",
                mGlassOn ? "ON" : "OFF");
        } else {
            const bool wasGlass = mGlassOn;
            if (ImGui::ToggleButton("Glass##LGGlass", &mGlassOn)) {
                if (!wasGlass && mGlassOn) {
                    if (mOpacity < 0.85f) mOpacity = 0.85f;
                    if (mOpacity > 0.95f) mOpacity = 0.95f;
                }
                applyGlassAlphaToCurrentContext();
                mPrefsDirty = true;
                savePrefsNow();
            }
            ImGui::TimedTooltip::TextMD(
                "**Glass Backdrop (%s -- %.0f%%)**\n\n"
                "- **ON:** True live translucency over X-Plane.\n"
                "- **OFF:** 100%% opaque neutral backdrop (slider controls Theme Saturation).",
                liveGlass ? "ON" : "OFF",
                mOpacity * 100.0f);
        }

        if (verticalPopover && mConfig.enableCursorToggle) {
            const float btnH = ImGui::GetFrameHeight();
            ImGui::SameLine(popColX + popCtrlW - 24.0f);
            renderCursorToggleButton(24.0f, btnH, isLightBg);
        }

        if (verticalPopover) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(liveGlass ? "Opacity" : "Tint");
            ImGui::SameLine(popColX);
            ImGui::SetNextItemWidth(popCtrlW);
        } else {
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::SetNextItemWidth(78.0f);
        }

        const char* sliderLbl = verticalPopover
            ? "###LGOpacityPop"
            : (liveGlass ? "Opacity###LGOpacityBar" : "Saturation###LGOpacityBar");
        const float resetDefault = liveGlass ? 0.95f : 0.72f;
        if (ImGui::PercentSliderWithReset(sliderLbl, &mOpacity, resetDefault, 0.10f, 1.00f, "%.0f%%")) {
            mOpacity = ClampOpacityValue(mOpacity);
            applyGlassAlphaToCurrentContext();
            mPrefsDirty = true;
            savePrefsNow();
        }
        ImGui::TimedTooltip::TextMD(
            liveGlass
                ? "**Glass Opacity (`%.0f%%`)**\n\nScroll wheel or drag to tune live translucency (`10%%..100%%`)."
                : "**Theme Saturation (`%.0f%%`)**\n\nTunes theme tint over a 100%% opaque neutral backdrop with 0%% see-through.",
            mOpacity * 100.0f);
    } else if (verticalPopover && mConfig.enableCursorToggle) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Cursors");
        ImGui::SameLine(popColX);
        renderCursorToggleButton(24.0f, ImGui::GetFrameHeight(), isLightBg);
    }
}

void FWLLuiGeeWindow::commitPendingZoomIfNeeded(int measuredChromeW, int measuredChromeH) {
    mLastMeasuredChromeW = (std::max)(8, measuredChromeW);
    mLastMeasuredChromeH = (std::max)(24, measuredChromeH);

    // If the user manually drag-resized a resizable=true window (without a zoom change),
    // update the 1.0x baseline dimensions to match their chosen size!
    if (mConfig.resizable && IsInsideSim() && !mNeedInitialZoomScale &&
        std::fabs(mContentZoom - mCommittedZoom) <= 0.001f) {
        int l = 0, t = 0, r = 0, b = 0;
        GetWindowGeometry(l, t, r, b);
        const int curW = r - l;
        const int curH = t - b;
        if (mLastFrameWinW > 0 && mLastFrameWinH > 0 &&
            (curW != mLastFrameWinW || curH != mLastFrameWinH) &&
            mCommittedZoom > 0.05f) {
            mBaseWidth  = mLastMeasuredChromeW + static_cast<int>(std::round(static_cast<float>((std::max)(0, curW - mLastMeasuredChromeW)) / mCommittedZoom));
            mBaseHeight = mLastMeasuredChromeH + static_cast<int>(std::round(static_cast<float>((std::max)(0, curH - mLastMeasuredChromeH)) / mCommittedZoom));
            SetBaselineWindowSize(mBaseWidth, mBaseHeight);
            mHasPriorFitGeom = false;
        }
        mLastFrameWinW = curW;
        mLastFrameWinH = curH;
    }

    if (!mConfig.enableZoom || !mConfig.scaleOnZoom) {
        mCommittedZoom = mContentZoom;
        mNeedInitialZoomScale = false;
        return;
    }

    if (mNeedInitialZoomScale) {
        mNeedInitialZoomScale = false;
        if (std::fabs(mContentZoom - 1.0f) > 0.001f) {
            SetUnscaledChrome(mLastMeasuredChromeW, mLastMeasuredChromeH);
            SetBaselineWindowSize(mBaseWidth, mBaseHeight);
            ResizeToScale(mContentZoom, 1.0f);
            mCommittedZoom = mContentZoom;
            if (IsInsideSim()) {
                int l = 0, t = 0, r = 0, b = 0;
                GetWindowGeometry(l, t, r, b);
                mLastFrameWinW = r - l;
                mLastFrameWinH = t - b;
            }
        }
        return;
    }

    const bool vrZoomDebouncing = IsInVR() && (mVrZoomDebounceUntil > 0.0) && (ImGui::GetTime() < mVrZoomDebounceUntil);
    if (!mZoomSliderDragging && !vrZoomDebouncing && std::fabs(mContentZoom - mCommittedZoom) > 0.001f) {
        mVrZoomDebounceUntil = -1.0;
        mCommittedZoom = mContentZoom;
        SetUnscaledChrome(mLastMeasuredChromeW, mLastMeasuredChromeH);
        SetBaselineWindowSize(mBaseWidth, mBaseHeight);
        // Always resize from the exact 1.0x baseline (zero cumulative rounding or clamp drift!)
        ResizeToScale(mCommittedZoom, 1.0f);
        if (IsInsideSim()) {
            int l = 0, t = 0, r = 0, b = 0;
            GetWindowGeometry(l, t, r, b);
            mLastFrameWinW = r - l;
            mLastFrameWinH = t - b;
        }
        trackGeometryForPersistence();
    }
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

    // 1. ABC-style 100% Opaque Neutral Backdrop when Glass is OFF or Popped Out ("Saturation" mode)
    const bool supportsTransparency = IsSelfDecorated() && !IsPoppedOut();
    const bool effectiveGlass = supportsTransparency && mGlassOn;
    if (!mEffectiveGlassInit) {
        mEffectiveGlassInit = true;
        mWasEffectiveGlass = effectiveGlass;
    } else if (!mWasEffectiveGlass && effectiveGlass) {
        // Transitioned into live Glass translucency (either Glass OFF->ON or Pop-Out -> Pop-In):
        // clamp opacity into [85%..95%] so lowering Saturation while popped out never returns
        // the window nearly invisible in-sim!
        if (mOpacity < 0.85f || mOpacity > 0.95f) {
            mOpacity = std::clamp(mOpacity, 0.85f, 0.95f);
            applyGlassAlphaToCurrentContext();
            mPrefsDirty = true;
            savePrefsNow();
        }
    }
    mWasEffectiveGlass = effectiveGlass;
    const ImVec2 winPos = ImGui::GetWindowPos();
    const ImVec2 winSz  = ImGui::GetWindowSize();
    if (!effectiveGlass && winSz.x > 0.0f && winSz.y > 0.0f) {
        const ImVec4& winBg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        const float bgLuma = 0.299f * winBg.x + 0.587f * winBg.y + 0.114f * winBg.z;
        const ImU32 neutralU32 = (bgLuma >= 0.5f)
            ? IM_COL32(236, 238, 242, 255)
            : IM_COL32(36, 38, 42, 255);
        ImGui::GetBackgroundDrawList()->AddRectFilled(
            winPos,
            ImVec2(winPos.x + winSz.x, winPos.y + winSz.y),
            neutralU32,
            ImGui::GetStyle().WindowRounding);
    }

    const bool inVR = IsInVR();
    const bool inSimSelfResizable =
        IsInsideSim() && (GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
    // Self-decorated windows (decoration=2/3) get NO native X-Plane titlebar or [X] in VR either!
    // Render Row 1 ([X], [Gear?], Title) in both 2D in-sim AND VR; only omit [Pop-Out] & 2D drag hook in VR.
    const bool showDragBar = IsSelfDecorated() && !IsPoppedOut();
    const bool showPopOutBtn = showDragBar && !inVR;
    const bool showDockBtn = IsPoppedOut() && !inVR;
    const bool showFitBtn = mConfig.resizable && mConfig.enableZoom && mConfig.scaleOnZoom && mConfig.enableFit;
    const bool hasAnyControls = mConfig.enableTheme || mConfig.enableGlass || mConfig.enableZoom || showFitBtn || mConfig.enableCursorToggle;
    const float minInlinePanelW =
        (mConfig.enableTheme ? 160.0f : 0.0f) +
        (mConfig.enableGlass ? 215.0f : 0.0f) +
        (mConfig.enableZoom ? 178.0f : 0.0f) +
        (showFitBtn ? 38.0f : 0.0f) +
        (mConfig.enableCursorToggle ? 30.0f : 0.0f) +
        (showDockBtn ? 32.0f : 0.0f) + 34.0f;
    const bool useCompactGear = hasAnyControls &&
        (mConfig.chromeStyle == LuiGeeChromeStyle::Widget || winSz.x < (std::max)(500.0f, minInlinePanelW));

    const float padX = (std::max)(inSimSelfResizable ? 17.0f : 8.0f, ImGui::GetStyle().WindowPadding.x);
    const float topBarY = inSimSelfResizable ? 6.0f : 4.0f;
    const float barItemH = 18.0f;
    const ImVec4 winBg4 = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    const bool isLightBg = (winBg4.x * 0.299f + winBg4.y * 0.587f + winBg4.z * 0.114f) > 0.55f;

    ImGui::PushID("##FWLLuiGeeChrome");
    mZoomSliderDragging = false; // Reset every frame so closing the [Gear] popup never strands dragging=true
    ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");
    if (!smallFont) smallFont = flywithlua::GetFontByName("Roboto-Regular");
    ImFont* bodyFont  = flywithlua::GetFontByName("Roboto-Regular-16");
    if (!bodyFont) bodyFont = flywithlua::GetFontByName("Roboto-Regular");

    bool openGearPopup = false;
    const bool gearPopupWasOpen = ImGui::IsPopupOpen("##LGAppearancePopup");
    const bool isWindowMoving = IsWindowMoving();
    float popupAnchorY = ImGui::GetStyle().WindowPadding.y;

    // ------------------------------------------------------------------------
    // ROW 1: In-Sim Self-Decorated Drag Bar ([X] [Gear?] | Monospace Title | [Pop-Out])
    // ------------------------------------------------------------------------
    if (showDragBar) {
        if (smallFont) ImGui::PushFont(smallFont);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float closeW = 22.0f;
        const float popW   = showPopOutBtn ? 22.0f : 0.0f;
        const float gearW  = useCompactGear ? 22.0f : 0.0f;
        const float leftBtnsW = closeW + (useCompactGear ? (gearW + 4.0f) : 0.0f);

        // Close [X] button (far left)
        ImGui::SetCursorPos(ImVec2(padX, topBarY));
        ImGui::PushStyleColor(ImGuiCol_Button, isLightBg ? ImVec4(0.76f, 0.78f, 0.82f, 0.55f) : ImVec4(0.32f, 0.34f, 0.38f, 0.38f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.24f, 0.24f, 0.92f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.65f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 1.0f));
        if (ImGui::ButtonLink("X##LGClose", ImVec2(closeW, barItemH))) {
            setVisible(false);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::TimedTooltip::TextMD("Close window.");

        // Optional compact [Gear] appearance button on top-left next to [X]
        // (anchored to top-left so neither the button nor its dropdown moves during Zoom!)
        if (useCompactGear) {
            const float gearX = padX + closeW + 4.0f;
            ImGui::SetCursorPos(ImVec2(gearX, topBarY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LGGearBtn", ImVec2(gearW, barItemH)) && !gearPopupWasOpen && !isWindowMoving) {
                openGearPopup = true;
            }
            const bool gHov = ImGui::IsItemHovered();
            const ImU32 gCol = gHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            drawGearIcon(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), gCol);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Window Zoom & Appearance**\n\nClick to adjust Zoom, Theme, Glass, and Opacity/Saturation.");
        }

        // Pop-Out icon button (far right, 2D in-sim only -- not applicable in VR)
        if (showPopOutBtn) {
            const float popX = (std::max)(padX + leftBtnsW + 24.0f, winSz.x - padX - popW);
            ImGui::SetCursorPos(ImVec2(popX, topBarY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LGPopOut", ImVec2(popW, barItemH))) {
                requestPendingPositionMode(xplm_WindowPopOut);
            }
            const bool pHov = ImGui::IsItemHovered();
            const ImU32 pCol = pHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            drawPopGlyph(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), pCol, false);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Pop Out Window**\n\nDetach into a separate OS desktop window.");
        }

        // Full-width title bar (also acts as left-drag zone in 2D in-sim; VR uses native 3D quad handle)
        const int dragL = static_cast<int>(padX + leftBtnsW + 6.0f);
        const int dragR = static_cast<int>((std::max)(static_cast<float>(dragL + 24),
                                                      winSz.x - padX - (showPopOutBtn ? (popW + 6.0f) : 0.0f)));
        const int dragT = static_cast<int>(topBarY);
        const int dragB = static_cast<int>(topBarY + barItemH);
        if (!inVR) {
            SetWindowDragArea(dragL, dragT, dragR, dragB);
        } else {
            ClearWindowDragArea();
        }

        const ImVec2 stripMin(winPos.x + static_cast<float>(dragL), winPos.y + topBarY);
        const ImVec2 stripMax(winPos.x + static_cast<float>(dragR), winPos.y + topBarY + barItemH);
        const bool dragHovered = !inVR && ImGui::IsMouseHoveringRect(stripMin, stripMax) && !IsWindowMoving();
        const bool dragActive  = !inVR && IsWindowMoving();

        const ImU32 trackCol = isLightBg
            ? ((dragHovered || dragActive) ? IM_COL32(0, 0, 0, 26) : IM_COL32(0, 0, 0, 12))
            : ((dragHovered || dragActive) ? IM_COL32(255, 255, 255, 18) : IM_COL32(255, 255, 255, 7));
        dl->AddRectFilled(stripMin, stripMax, trackCol, 3.0f);

        const float midX = 0.5f * (stripMin.x + stripMax.x);
        const float midY = 0.5f * (stripMin.y + stripMax.y);
        if (!mSavedTitle.empty()) {
            ImFont* barFont = flywithlua::GetFontByName("RobotoMono-Regular-13");
            if (!barFont) barFont = ImGui::GetDefaultFont();
            if (!barFont) barFont = ImGui::GetFont();
            const float fSz = barFont ? barFont->LegacySize : ImGui::GetFontSize();
            const ImVec2 tSz = barFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, mSavedTitle.c_str());
            const float tx = (std::max)(stripMin.x + 8.0f, midX - 0.5f * tSz.x);
            const float ty = midY - 0.5f * tSz.y;
            const ImVec4 textCol4 = ImGui::GetStyleColorVec4(ImGuiCol_Text);
            const ImU32 tCol = ImGui::GetColorU32(ImVec4(
                textCol4.x, textCol4.y, textCol4.z,
                dragActive ? 0.96f : (dragHovered ? 0.92f : 0.85f)));
            dl->PushClipRect(stripMin, stripMax, true);
            dl->AddText(barFont, fSz, ImVec2(tx, ty), tCol, mSavedTitle.c_str());
            dl->PopClipRect();
        }
        if ((dragHovered || dragActive) && mCursorsEnabled) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        if (!inVR) {
            ImGui::TimedTooltip::TextMDProxy(
                ImGui::GetID("##LGDragBar"),
                dragHovered,
                "**Window Drag Bar**\n\nLeft-drag here (or right-drag anywhere inside the window) to move it.");
        }

        if (smallFont) ImGui::PopFont();
        popupAnchorY = topBarY + barItemH + 4.0f;
        ImGui::SetCursorPos(ImVec2(padX, topBarY + barItemH + 6.0f));
    } else {
        ClearWindowDragArea();
        popupAnchorY = ImGui::GetStyle().WindowPadding.y;
        ImGui::SetCursorPos(ImVec2(padX, ImGui::GetStyle().WindowPadding.y));
    }

    // ------------------------------------------------------------------------
    // ROW 2: Fixed 1.0x Chrome Bar (Panel mode >= 500px) OR Compact Top-Right Controls (Popped-Out / VR Widget)
    // ------------------------------------------------------------------------
    if (smallFont) ImGui::PushFont(smallFont);
    if (hasAnyControls && !useCompactGear) {
        const float rowY = ImGui::GetCursorPosY();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
        const float btnH = ImGui::GetFrameHeight();

        // LEFT cluster (anchored to top-left zoom origin so Zoom & Fit stay stationary!):
        // Zoom: [-] [100%] [+] [undo] [Fit]
        const bool hasLeftZoom = mConfig.enableZoom || showFitBtn;
        if (hasLeftZoom) {
            if (mConfig.enableZoom) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted("Zoom:");
                ImGui::SameLine(0.0f, 4.0f);
                renderZoomSuite(false);
            }
            if (showFitBtn) {
                if (mConfig.enableZoom) ImGui::SameLine(0.0f, 4.0f);
                renderFitButton(btnH);
            }
        }

        // RIGHT cluster: Theme + Glass + Opacity/Saturation + [Cursor] (+ [Pop-In] when popped out)
        const bool hasRightAppearance = mConfig.enableTheme || mConfig.enableGlass;
        const bool hasRightControls = hasRightAppearance || mConfig.enableCursorToggle;
        if (hasRightControls) {
            const float themeW = mConfig.enableTheme ? (ImGui::CalcTextSize("Theme:").x + 4.0f + 104.0f) : 0.0f;
            const float glassLblW = (supportsTransparency && mGlassOn)
                ? ImGui::CalcTextSize("Opacity").x
                : ImGui::CalcTextSize("Saturation").x;
            const float glassW = mConfig.enableGlass ? ((mConfig.enableTheme ? 10.0f : 0.0f) + 64.0f + 6.0f + 78.0f + 22.0f + glassLblW) : 0.0f;
            const float curW   = mConfig.enableCursorToggle ? ((hasRightAppearance ? 8.0f : 0.0f) + 24.0f) : 0.0f;
            const float rightClusterW = themeW + glassW + curW;
            const float dockInset = showDockBtn ? 30.0f : 0.0f;
            const float targetX   = winSz.x - padX - dockInset - rightClusterW;
            if (hasLeftZoom) {
                const float prevRightX = ImGui::GetItemRectMax().x - winPos.x;
                ImGui::SameLine((std::max)(prevRightX + 10.0f, targetX));
            } else {
                ImGui::SetCursorPos(ImVec2((std::max)(padX, targetX), rowY));
            }
            if (hasRightAppearance) {
                renderAppearanceControls(false, isLightBg);
            }
            if (mConfig.enableCursorToggle) {
                if (hasRightAppearance) ImGui::SameLine(0.0f, 8.0f);
                renderCursorToggleButton(24.0f, btnH, isLightBg);
            }
        }

        if (showDockBtn) {
            const float dockW = 24.0f;
            const float dockH = (std::max)(20.0f, btnH);
            ImGui::SetCursorPos(ImVec2((std::max)(padX, winSz.x - padX - dockW), rowY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LGDockBtn", ImVec2(dockW, dockH))) {
                requestPendingPositionMode(xplm_WindowPositionFree);
            }
            const bool dHov = ImGui::IsItemHovered();
            const ImU32 dCol = dHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            drawPopGlyph(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), dCol, true);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Pop In / Dock Window**\n\nReturn this window inside the X-Plane viewport.");
        }

        ImGui::PopStyleVar();
        ImGui::Separator();
    } else if (!showDragBar && (useCompactGear || showDockBtn)) {
        // Compact header strip when popped out or in VR in widget / narrow mode:
        // [Gear] anchored on top-left (stationary under Zoom!), [Pop-In / Dock] on top-right.
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float stripY = ImGui::GetCursorPosY();
        const float btnH = 20.0f;
        const float btnW = 22.0f;

        if (useCompactGear) {
            ImGui::SetCursorPos(ImVec2(padX, stripY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LGCompactGear", ImVec2(btnW, btnH)) && !gearPopupWasOpen && !isWindowMoving) {
                openGearPopup = true;
            }
            const bool gHov = ImGui::IsItemHovered();
            const ImU32 gCol = gHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            drawGearIcon(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), gCol);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Window Zoom & Appearance**\n\nClick to adjust Zoom, Theme, Glass, and Opacity/Saturation.");
        }
        if (showDockBtn) {
            ImGui::SetCursorPos(ImVec2((std::max)(padX + btnW + 8.0f, winSz.x - padX - btnW), stripY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LGCompactDock", ImVec2(btnW, btnH))) {
                requestPendingPositionMode(xplm_WindowPositionFree);
            }
            const bool dHov = ImGui::IsItemHovered();
            const ImU32 dCol = dHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            drawPopGlyph(dl, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), dCol, true);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Pop In / Dock Window**\n\nReturn this window inside the X-Plane viewport.");
        }
        popupAnchorY = stripY + btnH + 4.0f;
        ImGui::SetCursorPos(ImVec2(padX, stripY + btnH + 4.0f));
    }

    // Compact Widget Configurator popover (1.0x fixed, pinned to top-left below [Gear] so it
    // stays 100% stationary at the exact same screen pixel across 75%..200% zoom, always
    // 100% opaque, never opens while dragging, and auto-closes on drag or window defocus!)
    if (openGearPopup && !isWindowMoving) {
        ImGui::OpenPopup("##LGAppearancePopup");
    }
    ImGui::SetNextWindowPos(ImVec2(winPos.x + padX, winPos.y + popupAnchorY), ImGuiCond_Always);
    ImVec4 popBg = ImGui::GetStyleColorVec4(ImGuiCol_PopupBg);
    popBg.w = 1.0f;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, popBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(7.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5.0f, 4.0f));
    if (ImGui::BeginPopup("##LGAppearancePopup")) {
        if (isWindowMoving || (!IsPoppedOut() && !inVR && !IsWindowInFront())) {
            ImGui::CloseCurrentPopup();
        } else {
            renderAppearanceControls(true, isLightBg);
            ImGui::Spacing();
            const float btnH = ImGui::GetFrameHeight();
            const float closeBtnW = 54.0f;
            const float rowStartX = ImGui::GetCursorPosX();
            const float availW = ImGui::GetContentRegionAvail().x;
            if (showFitBtn) {
                renderFitButton(btnH);
                ImGui::SameLine();
            }
            if (availW > closeBtnW) {
                ImGui::SetCursorPosX(rowStartX + availW - closeBtnW);
            }
            if (ImGui::ButtonLink("Close##LGCloseCfg", ImVec2(closeBtnW, btnH))) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::TimedTooltip::TextMD("Close Widget Configurator (`Esc` or click `[⚙]` again).");
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
    if (mPendingThemeApply) {
        mPendingThemeApply = false;
        applyThemeToCurrentContext();
    }
    if (smallFont) ImGui::PopFont();

    // ------------------------------------------------------------------------
    // BODY REGION: Proportionally Zoomed Scrollable Child
    // ------------------------------------------------------------------------
    const bool hasFooter = (mConfig.onFooterRef != LUA_NOREF || !mConfig.onFooterName.empty());
    const float footerReserve = hasFooter ? (ImGui::GetFrameHeightWithSpacing() + 8.0f) : 0.0f;
    const ImVec2 availBeforeBody = ImGui::GetContentRegionAvail();
    const float bodyH = (std::max)(24.0f, availBeforeBody.y - footerReserve);
    const int measuredChromeW = static_cast<int>(std::round((std::max)(8.0f, winSz.x - availBeforeBody.x)));
    const int measuredChromeH = static_cast<int>(std::round((std::max)(24.0f, winSz.y - bodyH)));

    if (bodyFont) ImGui::PushFont(bodyFont);
    if (BeginLuiGeeChild("##LuiGeeBody", ImVec2(0.0f, bodyH), ImGuiWindowFlags_None)) {
        SetLuiGeeFontScale(mConfig.enableZoom ? mContentZoom : 1.0f);
        // Set active building window so imgui.ShowImGeeDemoContent() / Lua hooks see this window
        doBuild = [this](FlyWithLuaWindow&) {
            invokeLuaCallback(mConfig.onBuildRef, mConfig.onBuildName, true);
        };
        invokeBuildCallback();
        doBuild = nullptr;
        SetLuiGeeFontScale(1.0f);
    }
    ImGui::EndChild();
    if (bodyFont) ImGui::PopFont();

    // Optional fixed-1.0x Footer callback
    if (hasFooter) {
        ImGui::Separator();
        if (smallFont) ImGui::PushFont(smallFont);
        invokeLuaCallback(mConfig.onFooterRef, mConfig.onFooterName, true);
        if (smallFont) ImGui::PopFont();
    }

    // Reconcile committed Zoom -> ScaleWindowGeometry (works for both resizable & fixed-aspect!)
    commitPendingZoomIfNeeded(measuredChromeW, measuredChromeH);
    trackGeometryForPersistence();

    ImGui::PopID();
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
            cfg.width  = (cfg.chromeStyle == LuiGeeChromeStyle::Widget) ? 320 : 560;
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
