#include "FWLMacroBrowser.h"

#include "FlyWithLua.h"
#include "FlyWithLuaImGui.h"
#include "FWLSkunkCrafts.h"
#include "FWLWindowChrome.h"
#include "ImgWindow.h"
#include "contrib/imgee.h"

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace flywithlua {

extern int first_pass;

namespace macrobrowser {
namespace {

int gPendingTriggerIndex = -1;
bool gPendingRebuildMenus = false;
bool gPendingReloadScripts = false;
int gLastMainMonitorBoxelH = 0;
double gLastMonitorCheckTime = -100.0;

struct ScopedRestoreImGuiContext {
    ImGuiContext* prev;
    ScopedRestoreImGuiContext() : prev(ImGui::GetCurrentContext()) {}
    ~ScopedRestoreImGuiContext() {
        if (prev != nullptr && ImGui::GetCurrentContext() != prev) {
            ImGui::SetCurrentContext(prev);
        }
    }
};

bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return it != haystack.end();
}

WindowGeometry MakeDefaultBrowserGeometry() {
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    int w = 620;
    int h = 500;
    int cx = (scrL + scrR) / 2;
    int cy = (scrB + scrT) / 2;
    int left = cx - w / 2;
    int bottom = cy - h / 2;
    int top = bottom + h;
    if (top > scrT - 60) {
        top = scrT - 60;
        bottom = top - h;
    }
    return WindowGeometry(left, top, left + w, bottom);
}

class FWLMacroBrowserWindow : public ImgWindow {
public:
    FWLMacroBrowserWindow()
        : ImgWindow(
              flywithlua::LoadPersistedWindowGeometry("MacroBrowser", MakeDefaultBrowserGeometry(), 460, 300),
              xplm_WindowDecorationSelfDecoratedResizable,
              xplm_WindowLayerFloatingWindows,
              flywithlua::imgui_mouse_cursors != 0) {
        SetWindowTitle("FlyWithLua -- Macros Browser");
        SetWindowResizingLimits(460, 300, 1400, 1200);
        SetCaptureKeyboardOnMouseFocus(true);
        SetVisible(true);
    }

    ~FWLMacroBrowserWindow() override = default;

    void FocusSearchOnNextFrame() {
        mFocusSearch = true;
    }

    void SyncVR() {
        moveForVR();
    }

    void ProcessPendingChrome() {
        flywithlua::ProcessPendingWindowChromeActions("MacroBrowser", *this, mChromeState);
    }

    void SavePrefsBeforeClose() {
        flywithlua::SaveWindowGeometryNow("MacroBrowser", mChromeState, *this);
    }

protected:
    ImGuiWindowFlags_ beforeBegin() override {
        if (!mThemeApplied) {
            ImGui::StyleColorsCharcoal();
            mThemeApplied = true;
        }
        flywithlua::ApplyWindowChromeStyle(*this, mChromeState);
        return static_cast<ImGuiWindowFlags_>(ImGuiWindowFlags_NoCollapse);
    }

    void buildInterface() override {
        ImFont* bodyFont = flywithlua::GetFontByName("Roboto-Regular-16");
        if (!bodyFont) bodyFont = flywithlua::GetFontByName("Roboto-Regular");
        if (!bodyFont) bodyFont = flywithlua::GetDefaultFont();

        if (bodyFont) {
            ImGui::PushFont(bodyFont);
        }

        flywithlua::FWLWindowChromeConfig chromeCfg;
        chromeCfg.idPrefix = "MacroBrowser";
        chromeCfg.title = "FlyWithLua Macros Browser";
        chromeCfg.subtitle = "Search, toggle & launch any registered macro";
        chromeCfg.showPopOut = true;
        chromeCfg.showGlass = true;
        chromeCfg.showZoom = true;

        if (!flywithlua::BeginWindowChromeBody(*this, mChromeState, chromeCfg)) {
            flywithlua::EndWindowChromeBody();
            if (bodyFont) ImGui::PopFont();
            return;
        }

        std::vector<flywithlua::MacroSummary> allMacros = flywithlua::GetMacroSummaries();
        int regularCount = 0;
        int atcCount = 0;
        for (const auto& m : allMacros) {
            if (m.isATC) ++atcCount;
            else ++regularCount;
        }

        // --------------------------------------------------------------------
        // ROW 1: Search Bar (auto-focused on open, Enter runs first match)
        // --------------------------------------------------------------------
        const float clearBtnW = (mSearchBuf[0] != '\0') ? 28.0f : 0.0f;
        const float availW = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(std::max(160.0f, availW - clearBtnW - (clearBtnW > 0.0f ? ImGui::GetStyle().ItemSpacing.x : 0.0f)));
        if (mFocusSearch) {
            ImGui::SetKeyboardFocusHere();
            mFocusSearch = false;
        }
        bool enterPressed = ImGui::InputTextWithHint(
            "##MacroBrowserSearch",
            "Type to filter macros... (press Enter to run top match)",
            mSearchBuf,
            sizeof(mSearchBuf),
            ImGuiInputTextFlags_EnterReturnsTrue);

        if (mSearchBuf[0] != '\0') {
            ImGui::SameLine();
            if (ImGui::ButtonLink("x##ClearMacroSearch", ImVec2(24.0f, 0.0f))) {
                mSearchBuf[0] = '\0';
                mFocusSearch = true;
            }
            ImGui::TimedTooltip::TextMD("Clear search filter.");
        }

        // --------------------------------------------------------------------
        // ROW 2 (Compact 13px): Filters, Sort Order & Live Menu Page Size
        // --------------------------------------------------------------------
        ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");
        if (smallFont) ImGui::PushFont(smallFont);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 2.0f));

        if (atcCount > 0) {
            char atcLbl[48];
            std::snprintf(atcLbl, sizeof(atcLbl), "ATC (%d)", atcCount);
            ImGui::CheckboxLink(atcLbl, &mIncludeATC);
            ImGui::TimedTooltip::TextMD("Include macros registered via `add_ATC_macro()`.");
            ImGui::SameLine(0.0f, 8.0f);
        }

        ImGui::CheckboxLink("Switches only", &mSwitchesOnly);
        ImGui::TimedTooltip::TextMD("Show only toggleable ON/OFF switch macros.");

        ImGui::SameLine(0.0f, 8.0f);
        ImGui::TextDisabled("|");
        ImGui::SameLine(0.0f, 8.0f);

        // Macros Sort Order pulldown (applies to both this Browser and FlyWithLua Macros menu)
        static const char* const kMacroSortNames[] = {
            "Load Order",
            "A-Z (Name)",
            "Switches First (A-Z)"
        };
        static const char* const kMacroSortTips[] = {
            "**Load Order (Default):** Keep exact order scripts registered macros.",
            "**A-Z (Name):** Sort alphabetically and label overflow pages by letter range (e.g. `More Macros (M-Z)`).",
            "**Switches First (A-Z):** Group ON/OFF switch toggles at the top, followed by actions (both sorted A-Z)."
        };
        int sortMode = flywithlua::macro_sort_order;
        if (sortMode < 0 || sortMode > 2) sortMode = 0;

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Sort:");
        ImGui::SameLine(0.0f, 4.0f);
        if (ImGui::SelectPulldownMD("##MacroSortOrder", &sortMode, kMacroSortNames, 3, kMacroSortTips, 134.0f)) {
            if (sortMode != flywithlua::macro_sort_order) {
                flywithlua::macro_sort_order = sortMode;
                flywithlua::scu::UpdatePrefInIniFile("MacroSortOrder", std::to_string(sortMode));
                gPendingRebuildMenus = true;
            }
        }
        ImGui::TimedTooltip::TextMD(
            "**`FlyWithLua Macros` Sort Order (`MacroSortOrder`)**\n\n"
            "Controls sorting in both this Macros Browser and the `Plugins -> FlyWithLua -> FlyWithLua Macros` menu. "
            "In **A-Z** mode, overflow pages automatically display letter ranges (e.g. `More Macros (M-Z)`).\n\n"
            "*Saved automatically in `fwl_prefs.ini`.*");

        if (atcCount > 0) {
            static const char* const kATCSortNames[] = {
                "Load Order",
                "A-Z (Name)"
            };
            static const char* const kATCSortTips[] = {
                "**Load Order (Default):** Keep exact order scripts registered ATC macros.",
                "**A-Z (Name):** Sort `FlyWithLua ATC` alphabetically with letter-range overflow labels."
            };
            int atcSort = flywithlua::atc_macro_sort_order;
            if (atcSort < 0 || atcSort > 1) atcSort = 0;

            ImGui::SameLine(0.0f, 8.0f);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("ATC:");
            ImGui::SameLine(0.0f, 4.0f);
            if (ImGui::SelectPulldownMD("##ATCMacroSortOrder", &atcSort, kATCSortNames, 2, kATCSortTips, 98.0f)) {
                if (atcSort != flywithlua::atc_macro_sort_order) {
                    flywithlua::atc_macro_sort_order = atcSort;
                    flywithlua::scu::UpdatePrefInIniFile("ATCMacroSortOrder", std::to_string(atcSort));
                    gPendingRebuildMenus = true;
                }
            }
            ImGui::TimedTooltip::TextMD("**`FlyWithLua ATC` Sort Order (`ATCMacroSortOrder`)**\n\nIndependent sort order for the `FlyWithLua ATC` menu. Saved automatically.");
        }

        // Right-aligned Menu page size slider
        {
            int pageSize = flywithlua::max_macros_per_menu;
            if (pageSize < -1) pageSize = -1;
            if (pageSize > 40) pageSize = 40;

            char fmtBuf[32];
            if (pageSize < 0) {
                std::snprintf(fmtBuf, sizeof(fmtBuf), "Auto (%d)", flywithlua::GetEffectiveMacrosPerMenu());
            } else if (pageSize == 0) {
                std::snprintf(fmtBuf, sizeof(fmtBuf), "Flat (Off)");
            } else {
                std::snprintf(fmtBuf, sizeof(fmtBuf), "%d / menu", pageSize);
            }

            const float sliderW = 94.0f;
            const float pageLblW = ImGui::CalcTextSize("Page:").x;
            const float pageBlockW = pageLblW + 4.0f + sliderW;
            const float leftEndX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
            const float desiredRightX = ImGui::GetWindowContentRegionMax().x - pageBlockW;
            if (desiredRightX > leftEndX + 14.0f) {
                ImGui::SameLine(desiredRightX);
            } else {
                ImGui::SameLine(0.0f, 8.0f);
            }

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Page:");
            ImGui::SameLine(0.0f, 4.0f);
            ImGui::SetNextItemWidth(sliderW);
            if (ImGui::MouseWheelSlider("##MaxMacrosPerMenu", &pageSize, -1, 40, fmtBuf, 0, 1.0f)) {
                if (pageSize > 0 && pageSize < 5) {
                    pageSize = (flywithlua::max_macros_per_menu <= 0) ? 5 : 0;
                }
                if (pageSize != flywithlua::max_macros_per_menu) {
                    flywithlua::max_macros_per_menu = pageSize;
                    flywithlua::scu::UpdatePrefInIniFile("MaxMacrosPerMenu", std::to_string(pageSize));
                    gPendingRebuildMenus = true;
                }
            }
            ImGui::TimedTooltip::TextMD(
                "**Legacy `FlyWithLua Macros` Menu Pagination (`MaxMacrosPerMenu`)**\n\n"
                "When your script count exceeds this limit, FlyWithLua groups extra items into balanced 1-level-deep "
                "`More Macros (...)` submenus at the **top** of `FlyWithLua Macros` so nothing clips off the bottom of the screen.\n\n"
                "* **Auto (-1):** Automatically sizes from your main monitor height in boxels and reflows on resize / UI-scale change\n"
                "* **5-40:** Fixed items per menu page (updates immediately)\n"
                "* **0 (Flat):** Disable pagination\n"
                "* *Saved automatically in `fwl_prefs.ini`.*");
        }

        ImGui::PopStyleVar();
        if (smallFont) ImGui::PopFont();

        ImGui::Separator();

        // Filter macro list
        std::vector<flywithlua::MacroSummary> filtered;
        filtered.reserve(allMacros.size());
        for (const auto& m : allMacros) {
            if (m.isATC && !mIncludeATC) continue;
            if (mSwitchesOnly && !m.isSwitch) continue;
            if (mSearchBuf[0] != '\0' && !ContainsCaseInsensitive(m.name, mSearchBuf)) continue;
            filtered.push_back(m);
        }

        if (enterPressed && !filtered.empty()) {
            gPendingTriggerIndex = filtered.front().index;
        }

        // --------------------------------------------------------------------
        // SCROLLABLE VIRTUALIZED MACRO LIST
        // --------------------------------------------------------------------
        const float footerH = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y + 4.0f;
        if (ImGui::BeginChild("##MacroBrowserList", ImVec2(0.0f, -footerH), true)) {
            ImGui::SetWindowFontScale(mChromeState.contentZoom);
            if (!flywithlua::LuaIsRunning) {
                ImGui::Badge("LUA HALTED", ImGui::ImGuiBadgeVariant_Danger);
                ImGui::SameLine();
                ImGui::TextDisabled("Lua engine is stopped -- click Reload Scripts below to restart.");
                ImGui::Separator();
            }

            if (filtered.empty()) {
                if (allMacros.empty()) {
                    ImGui::TextDisabled("No FlyWithLua macros are currently registered by your active scripts.");
                } else {
                    ImGui::TextDisabled("No macros match \"%s\".", mSearchBuf);
                }
            } else {
                const float rowWidth = ImGui::GetContentRegionAvail().x;
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(filtered.size()));
                while (clipper.Step()) {
                    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                        const auto& m = filtered[static_cast<size_t>(row)];
                        ImGui::PushID(m.index);

                        if (m.isSwitch) {
                            bool state = m.isChecked;
                            if (ImGui::ToggleButton("##sw", &state)) {
                                gPendingTriggerIndex = m.index;
                            }
                            ImGui::SameLine();
                            if (ImGui::Selectable(m.name.c_str(), state, 0, ImVec2(std::max(100.0f, rowWidth - 135.0f), 0.0f))) {
                                gPendingTriggerIndex = m.index;
                            }
                            if (ImGui::IsItemHovered()) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            }
                            ImGui::SameLine(std::max(160.0f, rowWidth - 68.0f));
                            ImGui::Badge(state ? "ON" : "OFF",
                                         state ? ImGui::ImGuiBadgeVariant_Success : ImGui::ImGuiBadgeVariant_Default);
                            ImGui::TimedTooltip::TextMD(
                                "**Toggle Switch Macro**\n\nClick to toggle **%s** (%s). Synced with the X-Plane Plugins menu checkmark.",
                                m.name.c_str(), state ? "currently ON" : "currently OFF");
                        } else {
                            const float badgeW = m.isATC ? 50.0f : 52.0f;
                            if (ImGui::ButtonLink("Run", ImVec2(46.0f, 0.0f))) {
                                gPendingTriggerIndex = m.index;
                            }
                            ImGui::SameLine();
                            if (ImGui::Selectable(m.name.c_str(), false, 0, ImVec2(std::max(100.0f, rowWidth - badgeW - 64.0f), 0.0f))) {
                                gPendingTriggerIndex = m.index;
                            }
                            if (ImGui::IsItemHovered()) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            }
                            if (m.isATC) {
                                ImGui::SameLine(std::max(160.0f, rowWidth - 46.0f));
                                ImGui::Badge("ATC", ImGui::ImGuiBadgeVariant_Info);
                            }
                            ImGui::TimedTooltip::TextMD(
                                "**%s**\n\nClick to run this %s%s.",
                                m.name.c_str(),
                                m.isATC ? "ATC macro" : "macro",
                                m.hasCommandRef ? " (backed by X-Plane command)" : "");
                        }

                        ImGui::PopID();
                    }
                }
            }
            ImGui::SetWindowFontScale(1.0f);
        }
        ImGui::EndChild();

        // --------------------------------------------------------------------
        // FOOTER BAR
        // --------------------------------------------------------------------
        ImGui::Separator();
        ImGui::AlignTextToFramePadding();
        const int effPageSize = flywithlua::GetEffectiveMacrosPerMenu();
        if (effPageSize > 0 && regularCount > effPageSize) {
            int pages = (regularCount + effPageSize - 1) / effPageSize;
            ImGui::TextDisabled("Showing %zu of %zu macros  |  Menu split into %d pages (%d/page)",
                                filtered.size(), allMacros.size(), pages, effPageSize);
        } else {
            ImGui::TextDisabled("Showing %zu of %zu macros", filtered.size(), allMacros.size());
        }

        const float rightButtonsW = 186.0f;
        float rightX = ImGui::GetWindowWidth() - rightButtonsW - ImGui::GetStyle().WindowPadding.x;
        if (rightX > ImGui::GetCursorPosX() + 12.0f) {
            ImGui::SameLine(rightX);
        } else {
            ImGui::SameLine();
        }
        if (ImGui::ButtonLink("Reload Scripts")) {
            gPendingReloadScripts = true;
        }
        ImGui::TimedTooltip::TextMD("Reload all Lua scripts and refresh the macro list.");

        ImGui::SameLine();
        if (ImGui::ButtonLink("Close")) {
            SavePrefsBeforeClose();
            SetVisible(false);
        }

        flywithlua::EndWindowChromeBody();

        if (bodyFont) {
            ImGui::PopFont();
        }
    }

private:
    bool mThemeApplied = false;
    flywithlua::FWLWindowChromeState mChromeState;
    bool mFocusSearch = true;
    bool mIncludeATC = true;
    bool mSwitchesOnly = false;
    char mSearchBuf[128] = {};
};

std::shared_ptr<FWLMacroBrowserWindow> gBrowserWindow;

} // namespace

void OnPluginEnable() {
    gPendingTriggerIndex = -1;
    gPendingRebuildMenus = false;
    gPendingReloadScripts = false;
    gLastMainMonitorBoxelH = 0;
    gLastMonitorCheckTime = -100.0;
}

void OpenWindow() {
    if (!ImgWindow::sFontAtlas) {
        return;
    }
    if (!gBrowserWindow) {
        ScopedRestoreImGuiContext restore;
        gBrowserWindow = std::make_shared<FWLMacroBrowserWindow>();
    } else {
        gBrowserWindow->SetVisible(true);
        gBrowserWindow->BringWindowToFront();
        gBrowserWindow->FocusSearchOnNextFrame();
    }
}

void CloseWindow() {
    if (gBrowserWindow) {
        gBrowserWindow->SavePrefsBeforeClose();
        gBrowserWindow->SetVisible(false);
        gBrowserWindow.reset();
    }
}

void ToggleWindow() {
    if (IsWindowOpen()) {
        if (gBrowserWindow) {
            gBrowserWindow->SavePrefsBeforeClose();
            gBrowserWindow->SetVisible(false);
        }
    } else {
        OpenWindow();
    }
}

bool IsWindowOpen() {
    return gBrowserWindow && gBrowserWindow->GetVisible();
}

void OnFlightLoopTick() {
    // Monitor main monitor height in boxels (~1 Hz) so Auto menu pagination
    // reflows cleanly whenever the user resizes X-Plane or changes UI scaling.
    double now = static_cast<double>(XPLMGetElapsedTime());
    if ((now - gLastMonitorCheckTime) >= 1.0) {
        gLastMonitorCheckTime = now;
        int scrL = 0, scrT = 0, scrR = 0, scrB = 0;
        ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
        int curBoxelH = scrT - scrB;
        if (curBoxelH > 0) {
            if (gLastMainMonitorBoxelH > 0 && curBoxelH != gLastMainMonitorBoxelH &&
                flywithlua::max_macros_per_menu < 0) {
                gPendingRebuildMenus = true;
            }
            gLastMainMonitorBoxelH = curBoxelH;
        }
    }

    if (gPendingReloadScripts) {
        gPendingReloadScripts = false;
        flywithlua::logMsg(logToDevCon, "FlyWithLua: User forced a script reload from Macros Browser.");
        flywithlua::first_pass = 0;
        flywithlua::ReadAllScriptFiles();
    }

    if (gPendingRebuildMenus) {
        gPendingRebuildMenus = false;
        flywithlua::RebuildAllMacroMenus();
    }

    if (gPendingTriggerIndex >= 0) {
        int idx = gPendingTriggerIndex;
        gPendingTriggerIndex = -1;
        flywithlua::TriggerMacroByIndex(idx);
    }

    if (gBrowserWindow && gBrowserWindow->GetVisible()) {
        gBrowserWindow->ProcessPendingChrome();
        gBrowserWindow->SyncVR();
    }
}

} // namespace macrobrowser
} // namespace flywithlua
