#include "FWLMacroBrowser.h"

#include "FWLDevConsole.h"
#include "FlyWithLua.h"
#include "FlyWithLuaImGui.h"
#include "FWLSkunkCrafts.h"
#include "FWLWindowChrome.h"
#include "ImgWindow.h"
#include "contrib/imgee.h"
#include "imgui_internal.h"

#include <XPLMDisplay.h>
#include <XPLMProcessing.h>
#include <XPLMUtilities.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace flywithlua {

namespace macrobrowser {
namespace {

int gPendingTriggerIndex = -1;
bool gPendingRebuildMenus = false;
int gLastMainMonitorBoxelH = 0;
double gLastMonitorCheckTime = -100.0;
char gPersistedSearchBuf[128] = {};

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

bool NameLessCI(const std::string& a, const std::string& b) {
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

int TypeRank(const flywithlua::MacroSummary& m) {
    if (m.isSwitch) return 0;
    if (m.isATC) return 3;
    if (m.hasCommandRef) return 1;
    return 2;
}

const char* TypeLabel(const flywithlua::MacroSummary& m) {
    if (m.isSwitch) return "Switch";
    if (m.isATC) return "ATC";
    if (m.hasCommandRef) return "Cmd";
    return "Macro";
}

WindowGeometry MakeDefaultBrowserGeometry() {
    int scrL = 0, scrT = 0, scrR = 1920, scrB = 1080;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    const int macroCount = static_cast<int>(flywithlua::GetMacroSummaries().size());
    const int fittedH = 148 + std::max(4, macroCount) * 20;
    int w = 480;
    int h = std::clamp(fittedH, 230, 520);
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
    static constexpr int kMinBrowserW = 380;
    static constexpr int kMinBrowserH = 220;
    static constexpr int kMaxBrowserW = 1200;

    FWLMacroBrowserWindow()
        : ImgWindow(
              flywithlua::LoadPersistedWindowGeometry("MacroBrowser", MakeDefaultBrowserGeometry(), kMinBrowserW, kMinBrowserH),
              xplm_WindowDecorationSelfDecoratedResizable,
              xplm_WindowLayerFloatingWindows,
              flywithlua::imgui_mouse_cursors != 0) {
        SetWindowTitle("FlyWithLua -- Macros Browser");
        flywithlua::DisableImGuiIniPersistence();
        SetWindowResizingLimits(kMinBrowserW, kMinBrowserH, kMaxBrowserW, 1400);
        SetUnscaledChrome(46, 141);
        SetCaptureKeyboardOnMouseFocus(!IsInVR());
        std::snprintf(mSearchBuf, sizeof(mSearchBuf), "%s", gPersistedSearchBuf);
        mSortCol = 0; // Always start in classic Load Order; sorting this table never mutates X-Plane's legacy menu
        mSortAscending = true;
        SetVisible(true);
    }

    ~FWLMacroBrowserWindow() override = default;

    void FocusSearchOnNextFrame() {
        // Never auto-capture keyboard focus in VR (avoids popping up X-Plane's giant VR keyboard)
        if (!IsInVR()) {
            mFocusSearch = true;
        }
    }

    void SyncVR() {
        moveForVR();
    }

    void ProcessPendingChrome() {
        if (flywithlua::ProcessPendingWindowChromeActions("MacroBrowser", *this, mChromeState)) {
            SetWindowTitle("FlyWithLua -- Macros Browser");
        }
    }

    void SavePrefsBeforeClose() {
        std::snprintf(gPersistedSearchBuf, sizeof(gPersistedSearchBuf), "%s", mSearchBuf);
        flywithlua::SaveWindowGeometryNow("MacroBrowser", mChromeState, *this);
    }

protected:
    ImGuiWindowFlags_ beforeBegin() override {
        if (!mThemeApplied) {
            ImGui::StyleColorsCharcoal();
            mThemeApplied = true;
        }
        return flywithlua::ApplyWindowChromeStyle(*this, mChromeState);
    }

    void buildInterface() override {
        const bool inVR = IsInVR();
        SetCaptureKeyboardOnMouseFocus(!inVR);
        mVrWheelLatch.BeginFrame(inVR);

        // Single-click UX fix: when the search box has keyboard focus, left-clicking any button
        // outside its rect (including header buttons above it) releases ActiveId up front so
        // buttons fire immediately on the first click.
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            const ImGuiID activeId = ImGui::GetActiveID();
            const ImVec2 mp = ImGui::GetMousePos();
            if (activeId != 0 && activeId == mSearchItemId &&
                mLastSearchRectMax.x > mLastSearchRectMin.x &&
                mLastSearchRectMax.y > mLastSearchRectMin.y &&
                (mp.x < mLastSearchRectMin.x || mp.x > mLastSearchRectMax.x ||
                 mp.y < mLastSearchRectMin.y || mp.y > mLastSearchRectMax.y)) {
                ImGui::ClearActiveID();
            }
        }

        ImFont* bodyFont = flywithlua::GetFontByName("Roboto-Regular-16");
        if (!bodyFont) bodyFont = flywithlua::GetFontByName("Roboto-Regular");
        if (!bodyFont) bodyFont = flywithlua::GetDefaultFont();

        ImFont* smallFont = flywithlua::GetFontByName("Roboto-Regular-13");
        if (!smallFont) smallFont = bodyFont;

        if (bodyFont) {
            ImGui::PushFont(bodyFont);
        }

        flywithlua::FWLWindowChromeConfig chromeCfg;
        chromeCfg.idPrefix = "MacroBrowser";
        chromeCfg.title = "FlyWithLua Macros";
        chromeCfg.subtitle = "Search, toggle & run any registered macro";
        chromeCfg.showPopOut = true;
        chromeCfg.showGlass = true;
        chromeCfg.showZoom = true;
        chromeCfg.scaleWindowOnZoom = true;
        chromeCfg.compactTitleInDragBar = mExperimentalCompactTitle;

        if (!flywithlua::BeginWindowChromeBody(*this, mChromeState, chromeCfg)) {
            flywithlua::EndWindowChromeBody();
            if (bodyFont) ImGui::PopFont();
            return;
        }

        // Gather all registered macros and stamp each with its 1-based load order
        std::vector<flywithlua::MacroSummary> allMacros = flywithlua::GetMacroSummaries();
        int atcCount = 0;
        for (const auto& m : allMacros) {
            if (m.isATC) ++atcCount;
        }

        struct RowItem {
            flywithlua::MacroSummary summary;
            int loadOrder = 0;
        };
        std::vector<RowItem> rows;
        rows.reserve(allMacros.size());
        // Sort by raw registration index first to assign exact 1-based load order numbers
        std::vector<const flywithlua::MacroSummary*> byReg;
        byReg.reserve(allMacros.size());
        for (const auto& m : allMacros) byReg.push_back(&m);
        std::sort(byReg.begin(), byReg.end(), [](const auto* a, const auto* b) {
            return a->index < b->index;
        });
        int seq = 0;
        for (const auto* mp : byReg) {
            ++seq;
            if (mp->isATC && !mIncludeATC) continue;
            if (mSwitchesOnly && !mp->isSwitch) continue;
            if (mSearchBuf[0] != '\0' && !ContainsCaseInsensitive(mp->name, mSearchBuf)) continue;
            RowItem item;
            item.summary = *mp;
            item.loadOrder = seq;
            rows.push_back(std::move(item));
        }

        // --------------------------------------------------------------------
        // SINGLE COMPACT SEARCH + QUICK-FILTER BAR
        // --------------------------------------------------------------------
        if (smallFont) ImGui::PushFont(smallFont);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 3.0f));

        const float cbBoxW = ImGui::GetFrameHeight() + 6.0f;
        const float swFilterW = cbBoxW + ImGui::CalcTextSize("Switches").x;
        char atcLbl[32] = {};
        float atcFilterW = 0.0f;
        if (atcCount > 0) {
            std::snprintf(atcLbl, sizeof(atcLbl), "ATC (%d)", atcCount);
            atcFilterW = cbBoxW + ImGui::CalcTextSize(atcLbl).x + 8.0f;
        }
        const float clearW = 22.0f;
        const float clearGap = 3.0f;
        const float arrowBtnW = 22.0f;
        const float arrowGap = 2.0f;
        const float arrowClusterW = inVR ? (2.0f * (arrowGap + arrowBtnW)) : 0.0f;
        const float rightFiltersW = swFilterW + atcFilterW + 10.0f;
        const float searchW = std::max(120.0f, ImGui::GetContentRegionAvail().x - rightFiltersW - clearW - clearGap - arrowClusterW);

        if (mFocusSearch) {
            if (!inVR) {
                ImGui::SetKeyboardFocusHere();
            }
            mFocusSearch = false;
        }
        char prevSearchBuf[sizeof(mSearchBuf)];
        std::memcpy(prevSearchBuf, mSearchBuf, sizeof(mSearchBuf));
        mPendingArrowDelta = 0;
        bool enterPressed = flywithlua::DrawFilterInputWithHint(
            "##MacroBrowserSearch",
            "Type to filter... (Up/Down select, Enter runs)",
            mSearchBuf,
            sizeof(mSearchBuf),
            searchW,
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackHistory,
            &FWLMacroBrowserWindow::SearchInputCallbackStub,
            this);
        mSearchItemId = ImGui::GetItemID();
        mLastSearchRectMin = ImGui::GetItemRectMin();
        mLastSearchRectMax = ImGui::GetItemRectMax();

        // Mouse-wheel / VR thumbstick result stepping with forgiving VR capture halo
        // (Natural List Order: wheel DOWN steps +1 down the filtered list; wheel UP steps -1 up).
        bool wheelStepped = false;
        const float wheel = mVrWheelLatch.EndItem(
            inVR,
            mLastSearchRectMin,
            mLastSearchRectMax,
            ImGui::IsItemHovered(),
            true);
        if (std::fabs(wheel) > 0.001f) {
            mPendingArrowDelta += (wheel < 0.0f) ? 1 : -1;
            wheelStepped = true;
        }
        const bool searchTextChanged = (std::strcmp(prevSearchBuf, mSearchBuf) != 0);
        if (searchTextChanged) {
            if (mSearchBuf[0] != '\0') {
                // Non-empty filter query: auto-target the top matching row once filtered below.
                mSelectFirstMatch = true;
                mScrollToBreadcrumb = true;
            } else {
                // Search cleared back to empty: return to true no-selection state.
                mSelectedMacroIndex = -1;
                mSelectFirstMatch = false;
            }
        }
        if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            mSelectedMacroIndex = -1;
            mSelectFirstMatch = false;
        }
        const bool searchFocused = ImGui::IsItemActive() || enterPressed;
        if (enterPressed) {
            // Re-focus immediately with cursor at the end in 2D so pressing Enter again toggles/re-runs
            // the active breadcrumb row cleanly without moving focus out of the search box.
            if (!inVR) {
                mFocusSearch = true;
                mMoveCursorToEnd = true;
            }
        }

        const bool anyFilterActive = (mSearchBuf[0] != '\0' || mSwitchesOnly);
        const float filterRowH = ImGui::GetFrameHeight();
        ImGui::SameLine(0.0f, clearGap);
        if (flywithlua::DrawClearFilterButton(
                "##ClearMacroFilter",
                anyFilterActive,
                clearW,
                filterRowH,
                "**Reset Macro Filters**\n\nClears the filter text **and** turns off the **Switches** (toggle-only) constraint so all macros are shown.",
                "**Reset Macro Filters**  <pill bg=#555B66 fg=#F0F2F5>IDLE</pill>\n\nNo filter text or **Switches** constraint is currently active. Once you filter macros, click here to reset both.")) {
            mSearchBuf[0] = '\0';
            mSwitchesOnly = false;
            mSelectedMacroIndex = -1;
            mSelectFirstMatch = false;
            if (!inVR) {
                mFocusSearch = true;
            }
        }

        // In VR only: compact [Up] / [Down] result-stepping buttons right next to [x] Clear
        // (steps the highlighted macro row without opening X-Plane's giant VR keyboard).
        if (inVR) {
            auto drawStepBtn = [&](const char* id, const char* iconName, const char* tipMD) -> bool {
                const bool clicked = ImGui::ButtonLink(id, ImVec2(arrowBtnW, filterRowH));
                const ImVec2 bMin = ImGui::GetItemRectMin();
                const ImVec2 bMax = ImGui::GetItemRectMax();
                const bool hov = ImGui::IsItemHovered();
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const float iconSz = std::max(10.0f, std::floor(std::min(arrowBtnW, filterRowH) * 0.50f));
                const float ix = std::floor(0.5f * (bMin.x + bMax.x - iconSz) + 0.5f);
                const float iy = std::floor(0.5f * (bMin.y + bMax.y - iconSz) + 0.5f);
                ImVec4 txtCol = ImGui::GetStyleColorVec4(ImGuiCol_Text);
                if (!hov) {
                    txtCol.w *= 0.88f;
                }
                ImGui::DrawVectorIcon(dl, ImVec2(ix, iy), iconSz, ImGui::ColorConvertFloat4ToU32(txtCol), iconName);
                ImGui::TimedTooltip::TextMD("%s", tipMD);
                return clicked;
            };

            ImGui::SameLine(0.0f, arrowGap);
            if (drawStepBtn(
                    "##MacroStepUp",
                    "arrow-up",
                    "**Previous Macro** (<kbd>\xE2\x86\x91</kbd>)\n\nMoves selection up one row in the macro list without opening the VR keyboard.")) {
                mPendingArrowDelta -= 1;
                wheelStepped = true;
            }

            ImGui::SameLine(0.0f, arrowGap);
            if (drawStepBtn(
                    "##MacroStepDown",
                    "arrow-down",
                    "**Next Macro** (<kbd>\xE2\x86\x93</kbd>)\n\nMoves selection down one row in the macro list without opening the VR keyboard.")) {
                mPendingArrowDelta += 1;
                wheelStepped = true;
            }
        }

        ImGui::SameLine(0.0f, 10.0f);
        if (ImGui::CheckboxLink("Switches##MacroSwOnly", &mSwitchesOnly)) {
            mScrollToBreadcrumb = true;
        }
        ImGui::TimedTooltip::TextMD("Show only toggleable ON/OFF switch macros.");

        if (atcCount > 0) {
            ImGui::SameLine(0.0f, 8.0f);
            if (ImGui::CheckboxLink(atcLbl, &mIncludeATC)) {
                mScrollToBreadcrumb = true;
            }
            ImGui::TimedTooltip::TextMD("Include macros registered via `add_ATC_macro()`.");
        }

        ImGui::PopStyleVar();
        if (smallFont) ImGui::PopFont();

        // --------------------------------------------------------------------
        // COMPACT SORTABLE MACRO TABLE (Click column headers to sort!)
        // --------------------------------------------------------------------
        if (smallFont) ImGui::PushFont(smallFont);
        // Compute exact 1-line footer height in smallFont so zero dead gap remains at bottom
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
        const float footerH = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
        ImGui::PopStyleVar();

        const float zoom = mChromeState.contentZoom;
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(6.0f * zoom, 2.0f * zoom));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f * zoom, 1.0f * zoom));

        if (!flywithlua::LuaIsRunning) {
            ImGui::Badge("LUA HALTED", ImGui::ImGuiBadgeVariant_Danger);
            ImGui::SameLine();
            ImGui::TextDisabled("Lua engine is stopped -- click Reload Scripts below to restart.");
        }

        const ImGuiTableFlags tableFlags =
            ImGuiTableFlags_Sortable |
            ImGuiTableFlags_NoSavedSettings |
            ImGuiTableFlags_RowBg |
            ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_BordersOuter |
            ImGuiTableFlags_BordersInnerV |
            ImGuiTableFlags_SizingStretchProp |
            ImGuiTableFlags_PadOuterX;

        if (ImGui::BeginTable("##MacroTable", 3, tableFlags, ImVec2(0.0f, -footerH))) {
            ImGui::SetWindowFontScale(mChromeState.contentZoom);

            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("#",
                                    ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort,
                                    30.0f * mChromeState.contentZoom, 0);
            ImGui::TableSetupColumn("Macro",
                                    ImGuiTableColumnFlags_WidthStretch,
                                    0.0f, 1);
            ImGui::TableSetupColumn("Type",
                                    ImGuiTableColumnFlags_WidthFixed,
                                    54.0f * mChromeState.contentZoom, 2);
            static const char* const kColHeaderTips[3] = {
                "**Sort by Load Order (`#`)**\n\nClick to sort macros by the original order scripts registered them (ascending or descending).\n\n*Affects only this window -- X-Plane's Plugins menu order is unchanged.*",
                "**Sort by Macro Name (`A-Z` / `Z-A`)**\n\nClick to sort macros alphabetically by name.\n\n*Affects only this window -- X-Plane's Plugins menu order is unchanged.*",
                "**Sort by Macro Type**\n\nClick to group macros by type (`Switch`, `Cmd`, `Macro`, `ATC`).\n\n*Affects only this window -- X-Plane's Plugins menu order is unchanged.*"
            };
            ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
            for (int col = 0; col < 3; ++col) {
                ImGui::TableSetColumnIndex(col);
                ImGui::TableHeader(ImGui::TableGetColumnName(col));
                if (ImGui::IsItemHovered()) {
                    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                }
                ImGui::TimedTooltip::TextMD("%s", kColHeaderTips[col]);
            }

            // Handle interactive header sort changes locally (never mutate X-Plane's legacy menu order!)
            if (ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs()) {
                if (specs->SpecsDirty && specs->SpecsCount > 0) {
                    const ImGuiTableColumnSortSpecs& s = specs->Specs[0];
                    mSortCol = static_cast<int>(s.ColumnUserID);
                    mSortAscending = (s.SortDirection == ImGuiSortDirection_Ascending);
                    mScrollToBreadcrumb = true;
                    specs->SpecsDirty = false;
                }
            }

            // Apply active sort order to filtered rows
            std::stable_sort(rows.begin(), rows.end(), [&](const RowItem& a, const RowItem& b) {
                bool less = false;
                if (mSortCol == 0) {
                    less = a.loadOrder < b.loadOrder;
                } else if (mSortCol == 1) {
                    less = NameLessCI(a.summary.name, b.summary.name);
                } else {
                    int ra = TypeRank(a.summary);
                    int rb = TypeRank(b.summary);
                    if (ra != rb) less = ra < rb;
                    else less = NameLessCI(a.summary.name, b.summary.name);
                }
                return mSortAscending ? less : !less;
            });

            // Resolve unified breadcrumb selection (single source of truth for mouse clicks + keyboard nav).
            // -1 means true "no selection": Enter does nothing, and Down Arrow advances to the first row (0).
            int selectedRow = -1;
            if (mSelectFirstMatch) {
                mSelectFirstMatch = false;
                if (!rows.empty()) {
                    selectedRow = 0;
                    mSelectedMacroIndex = rows[0].summary.index;
                } else {
                    mSelectedMacroIndex = -1;
                }
            } else if (mSelectedMacroIndex >= 0) {
                for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
                    if (rows[static_cast<size_t>(i)].summary.index == mSelectedMacroIndex) {
                        selectedRow = i;
                        break;
                    }
                }
                if (selectedRow < 0) {
                    // Previously selected macro is no longer visible under active filters -- nullify cleanly.
                    mSelectedMacroIndex = -1;
                }
            }

            // Apply Up/Down arrow (or search-box mouse-wheel / VR thumbstick) breadcrumb stepping
            if (!rows.empty() && mPendingArrowDelta != 0 && (searchFocused || wheelStepped)) {
                const int maxRow = static_cast<int>(rows.size()) - 1;
                if (selectedRow < 0) {
                    // From true no-selection state: Down enters at row 0 (first item); Up enters at last item.
                    selectedRow = (mPendingArrowDelta > 0) ? 0 : maxRow;
                } else {
                    selectedRow = std::clamp(selectedRow + mPendingArrowDelta, 0, maxRow);
                }
                mSelectedMacroIndex = rows[static_cast<size_t>(selectedRow)].summary.index;
                mScrollToBreadcrumb = true;
            }

            if (enterPressed && selectedRow >= 0) {
                gPendingTriggerIndex = rows[static_cast<size_t>(selectedRow)].summary.index;
            }

            if (rows.empty()) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(1);
                if (allMacros.empty()) {
                    ImGui::TextDisabled("No FlyWithLua macros registered.");
                } else {
                    ImGui::TextDisabled("No macros match \"%s\".", mSearchBuf);
                }
            } else {
                const float slotW = std::floor(ImGui::GetFontSize() * 0.78f * 1.90f + 0.5f) + 6.0f;
                const float tableLeftX = ImGui::GetWindowPos().x;
                ImDrawList* tblDL = ImGui::GetWindowDrawList();
                bool sawTargetInClipper = false;
                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(rows.size()));
                while (clipper.Step()) {
                    for (int r = clipper.DisplayStart; r < clipper.DisplayEnd; ++r) {
                        const auto& item = rows[static_cast<size_t>(r)];
                        const auto& m = item.summary;
                        const bool isHighlighted = (selectedRow >= 0 && r == selectedRow);
                        ImGui::TableNextRow();
                        if (isHighlighted && mScrollToBreadcrumb) {
                            ImGui::SetScrollHereY(0.5f);
                            sawTargetInClipper = true;
                            mScrollToBreadcrumb = false;
                        }
                        if (isHighlighted) {
                            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, IM_COL32(60, 120, 200, 62));
                        }
                        ImGui::PushID(m.index);

                        // Column 0: Load order #
                        ImGui::TableSetColumnIndex(0);
                        const float rowY0 = ImGui::GetCursorScreenPos().y;
                        ImGui::TextDisabled("%d", item.loadOrder);

                        // Column 1: Inline toggle or play chevron + clickable macro name
                        ImGui::TableSetColumnIndex(1);
                        if (m.isSwitch) {
                            bool state = m.isChecked;
                            if (ImGui::ToggleButton("##sw", &state)) {
                                gPendingTriggerIndex = m.index;
                                mSelectedMacroIndex = m.index;
                            }
                            ImGui::SameLine(0.0f, 6.0f);
                            if (state) {
                                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.94f, 0.65f, 1.0f));
                            }
                            if (ImGui::Selectable(m.name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) {
                                gPendingTriggerIndex = m.index;
                                mSelectedMacroIndex = m.index;
                            }
                            if (state) {
                                ImGui::PopStyleColor();
                            }
                            if (ImGui::IsItemHovered()) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            }
                            if (state) {
                                ImGui::TimedTooltip::TextMD(
                                    "**%s**  <badge=success>ON</badge>\n\n"
                                    "Click anywhere on this row or the switch to turn **OFF**.",
                                    m.name.c_str());
                            } else {
                                ImGui::TimedTooltip::TextMD(
                                    "**%s**  <pill bg=#555B66 fg=#F0F2F5>OFF</pill>\n\n"
                                    "Click anywhere on this row or the switch to turn **ON**.",
                                    m.name.c_str());
                            }
                        } else {
                            // Leave toggle slot cleanly blank so all macro titles align in one crisp column
                            ImGui::Dummy(ImVec2(slotW - 6.0f, ImGui::GetFrameHeight()));
                            ImGui::SameLine(0.0f, 6.0f);
                            if (ImGui::Selectable(m.name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) {
                                gPendingTriggerIndex = m.index;
                                mSelectedMacroIndex = m.index;
                            }
                            if (ImGui::IsItemHovered()) {
                                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            }
                            if (m.isATC) {
                                ImGui::TimedTooltip::TextMD(
                                    "**%s**  <badge=info>ATC</badge>\n\nClick anywhere on this row to run this ATC macro%s.",
                                    m.name.c_str(),
                                    m.hasCommandRef ? " (backed by X-Plane command)" : "");
                            } else if (m.hasCommandRef) {
                                ImGui::TimedTooltip::TextMD(
                                    "**%s**  <pill bg=#2563EB fg=#FFFFFF>CMD</pill>\n\nClick anywhere on this row to trigger this X-Plane command.",
                                    m.name.c_str());
                            } else {
                                ImGui::TimedTooltip::TextMD(
                                    "**%s**  <pill bg=#555B66 fg=#F0F2F5>MACRO</pill>\n\nClick anywhere on this row to run this macro.",
                                    m.name.c_str());
                            }
                        }

                        if (isHighlighted) {
                            const float rowY1 = ImGui::GetItemRectMax().y;
                            tblDL->AddRectFilled(
                                ImVec2(tableLeftX + 1.0f, rowY0 - 1.0f),
                                ImVec2(tableLeftX + 3.5f, rowY1 + 1.0f),
                                IM_COL32(100, 175, 255, 220));
                        }

                        // Column 2: Compact type label
                        ImGui::TableSetColumnIndex(2);
                        if (m.isSwitch) {
                            ImGui::TextColored(
                                m.isChecked ? ImVec4(0.45f, 0.90f, 0.58f, 1.0f) : ImVec4(0.62f, 0.66f, 0.72f, 0.85f),
                                "%s", m.isChecked ? "On" : "Switch");
                        } else if (m.isATC) {
                            ImGui::TextColored(ImVec4(0.50f, 0.82f, 1.0f, 0.95f), "ATC");
                        } else {
                            ImGui::TextDisabled("%s", TypeLabel(m));
                        }

                        ImGui::PopID();
                    }
                }
                if (clipper.ItemsHeight > 0.0f) {
                    mLastRowHeight = clipper.ItemsHeight;
                }
                // If the newly arrowed/selected breadcrumb row was outside the clipped viewport, scroll it into view
                if (mScrollToBreadcrumb && !sawTargetInClipper && selectedRow >= 0) {
                    const float rowH = (mLastRowHeight > 0.0f)
                        ? mLastRowHeight
                        : (ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().CellPadding.y * 2.0f);
                    const float viewH = ImGui::GetWindowHeight();
                    const float targetY = std::max(0.0f, static_cast<float>(selectedRow) * rowH - viewH * 0.4f);
                    ImGui::SetScrollY(std::min(targetY, ImGui::GetScrollMaxY()));
                    mScrollToBreadcrumb = false;
                }
            }

            ImGui::SetWindowFontScale(1.0f);
            ImGui::EndTable();
        }

        ImGui::PopStyleVar(2);

        // --------------------------------------------------------------------
        // LEAN SINGLE-LINE FOOTER
        // --------------------------------------------------------------------
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(5.0f, 2.0f));
        ImGui::AlignTextToFramePadding();
        if (rows.size() == allMacros.size()) {
            ImGui::TextDisabled("%zu macros", allMacros.size());
        } else {
            ImGui::TextDisabled("Showing %zu of %zu macros", rows.size(), allMacros.size());
        }

        // Subtle live A/B toggle for the experimental monospace drag-bar title (OFF by default)
        if (IsSelfDecorated() && !IsPoppedOut() && !IsInVR()) {
            ImGui::SameLine(0.0f, 8.0f);
            if (mExperimentalCompactTitle) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.40f, 0.64f, 0.72f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f, 0.50f, 0.78f, 0.90f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.22f, 0.24f, 0.29f, 0.48f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.28f, 0.32f, 0.38f, 0.78f));
            }
            if (ImGui::ButtonLink(mExperimentalCompactTitle ? "Bar Title##ExpHdr" : "Classic##ExpHdr")) {
                mExperimentalCompactTitle = !mExperimentalCompactTitle;
            }
            ImGui::PopStyleColor(2);
            ImGui::TimedTooltip::TextMD(
                mExperimentalCompactTitle
                    ? "**Experimental Bar Title**  <badge=info>ON</badge>\n\nShowing the window title in monospace inside the top drag bar with the subtitle promoted up a line.\n\nClick to switch back to the classic header."
                    : "**Experimental Bar Title**  <pill bg=#555B66 fg=#F0F2F5>OFF</pill>\n\nClick to preview moving the window title into the top monospace drag bar (promoting the subtitle up a line).");
        }

        const float padX2 = ImGui::GetStyle().FramePadding.x * 2.0f;
        const float consoleW = ImGui::CalcTextSize("Dev Console").x + padX2;
        const float reloadW = ImGui::CalcTextSize("Reload Scripts").x + padX2;
        const float btnGap = 6.0f;
        const float rightGroupW = consoleW + btnGap + reloadW;
        const float rx = ImGui::GetWindowContentRegionMax().x - rightGroupW;
        const float leftEndX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
        if (rx > leftEndX + 10.0f) {
            ImGui::SameLine(rx);
        } else {
            ImGui::SameLine();
        }
        const bool devConOpen = flywithlua::devcon::IsWindowOpen();
        if (devConOpen) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.40f, 0.64f, 0.85f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f, 0.50f, 0.78f, 0.95f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.46f, 0.72f, 1.0f, 0.85f));
        }
        if (ImGui::ButtonLink("Dev Console")) {
            mSelectedMacroIndex = -1;
            flywithlua::EnqueueFollowupCommand(flywithlua::MyToggleDevConsoleCommand);
        }
        if (devConOpen) {
            ImGui::PopStyleColor(3);
        }
        ImGui::TimedTooltip::TextMD(
            devConOpen
                ? "**FlyWithLua Developer Console**  <badge=success>OPEN</badge>\n\nClick to close the Developer Console window."
                : "**FlyWithLua Developer Console**  <pill bg=#555B66 fg=#F0F2F5>CLOSED</pill>\n\nClick to open the Developer Console window.");

        ImGui::SameLine(0.0f, btnGap);
        if (ImGui::ButtonLink("Reload Scripts")) {
            mSelectedMacroIndex = -1;
            flywithlua::EnqueueFollowupCommand(flywithlua::MyReloadScriptsCommand);
        }
        ImGui::TimedTooltip::TextMD("Reload all Lua scripts and refresh the macro list.");
        ImGui::PopStyleVar();

        if (smallFont) ImGui::PopFont();

        flywithlua::EndWindowChromeBody();

        if (bodyFont) {
            ImGui::PopFont();
        }
    }

private:
    static int SearchInputCallbackStub(ImGuiInputTextCallbackData* data) {
        auto* self = static_cast<FWLMacroBrowserWindow*>(data->UserData);
        if (!self) return 0;
        if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
            if (data->EventKey == ImGuiKey_DownArrow) {
                self->mPendingArrowDelta += 1;
            } else if (data->EventKey == ImGuiKey_UpArrow) {
                self->mPendingArrowDelta -= 1;
            }
            return 0;
        }
        if (self->mMoveCursorToEnd) {
            data->CursorPos = data->BufTextLen;
            data->SelectionStart = data->BufTextLen;
            data->SelectionEnd = data->BufTextLen;
            self->mMoveCursorToEnd = false;
        }
        return 0;
    }

    bool mThemeApplied = false;
    flywithlua::FWLWindowChromeState mChromeState;
    bool mFocusSearch = true;
    bool mMoveCursorToEnd = false;
    bool mSelectFirstMatch = false;
    bool mScrollToBreadcrumb = false;
    bool mExperimentalCompactTitle = false;
    int mPendingArrowDelta = 0;
    float mLastRowHeight = 0.0f;
    bool mIncludeATC = true;
    bool mSwitchesOnly = false;
    int mSortCol = 0;
    bool mSortAscending = true;
    int mSelectedMacroIndex = -1;
    char mSearchBuf[128] = {};
    ImGuiID mSearchItemId = 0;
    ImVec2 mLastSearchRectMin = ImVec2(0.0f, 0.0f);
    ImVec2 mLastSearchRectMax = ImVec2(0.0f, 0.0f);
    flywithlua::FWLVrWheelLatch mVrWheelLatch;
};

std::shared_ptr<FWLMacroBrowserWindow> gBrowserWindow;

} // namespace

void OnPluginEnable() {
    gPendingTriggerIndex = -1;
    gPendingRebuildMenus = false;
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

int GetMainMonitorBoxelHeight() {
    int scrL = 0, scrT = 0, scrR = 0, scrB = 0;
    ImgWindow::GetMainMonitorBoundsGlobal(&scrL, &scrT, &scrR, &scrB);
    return scrT - scrB;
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
