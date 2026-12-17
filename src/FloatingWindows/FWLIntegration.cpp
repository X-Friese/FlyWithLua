/*
 *   Floating Windows with imgui integration for FlyWithLua
 *   Copyright (C) 2018 Folke Will <folko@solhost.org>
 *   Released as public domain code.
 *
 */
#include <vector>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <sol.hpp>
#include <iostream>

#include <XPLMDataAccess.h>
#include <XPLMUtilities.h>
#include "FWLIntegration.h"
#include "FloatingWindow.h"
#include "FlyWithLuaWindow.h"
#include "FWLLuiGeeWindow.h"
#include "FWLDocWindow.h"
#include "contrib/ImgOverlayWindow.h"
#include "../FlyWithLuaImGui.h"
#include "../FlyWithLua.h"
#include "imgui/imgui_internal.h"
#include "FWLImGeeBindings.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace flwnd {

/**
 * A function, which returns a Lua callback function.
 *
 * This type allows to abstract away method how a callback is passed from lua, be that by name or directly by reference.
 * Using a provider allows to delay callback resolution until invocation time which often is useful when passing
 * callback by name: the callback function may not be defined yet when the callback is set, but it will be by the call
 * time. Prom pedantic perspective this is not a great practice but it does happen in existing scripts, so we support
 * it.
 */
typedef std::function<sol::protected_function()> CallbackProvider;

/**
 * A function, which sets some kind of callback for a floating (or ImGUI) window.
 *
 * This type is used by LuaSetCallbackByName and LuaSetCallbackByRef as a template parameter and is implemented by
 * LuaSetImguiBuilder and LuaSetOn???Callback functions.
 */
typedef void(CallbackSetter)(sol::light<FloatingWindow>, CallbackProvider const&);

std::vector<std::shared_ptr<FloatingWindow>> floatingWindows;
std::vector<ImTextureID> textureIDs;

#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
namespace {

std::unique_ptr<ImgOverlayWindow> sOverlayWindow;
bool sInDoEveryDraw = false;

std::string LuaOverlayArgToString(lua_State* L, int idx) {
    if (lua_type(L, idx) == LUA_TNUMBER) {
        // Push a copy so lua_tolstring does not mutate the caller's number slot in-place.
        lua_pushvalue(L, idx);
        size_t len = 0;
        const char* s = lua_tolstring(L, -1, &len);
        std::string out(s ? s : "", len);
        lua_pop(L, 1);
        return out;
    }
    if (lua_isstring(L, idx)) {
        size_t len = 0;
        const char* s = lua_tolstring(L, idx, &len);
        return std::string(s ? s : "", len);
    }
    if (lua_isboolean(L, idx)) {
        return lua_toboolean(L, idx) ? "true" : "false";
    }
    return std::string();
}

int LuaOverlayBubble(lua_State* L) {
    // Only intercept calls coming from do_every_draw() on 2D monitors; plain OpenGL
    // FloatingWindow::ondraw callbacks and VR sessions fall back cleanly to bubbles.lua.
    if (!sOverlayWindow || !sInDoEveryDraw || sOverlayWindow->IsInVR()) {
        lua_pushnil(L);
        return 1;
    }

    const float xPx = lua_isnumber(L, 1) ? static_cast<float>(lua_tonumber(L, 1)) : 20.0f;
    const float yPx = lua_isnumber(L, 2) ? static_cast<float>(lua_tonumber(L, 2)) : 0.0f;
    int tierInt = lua_isnumber(L, 3) ? static_cast<int>(lua_tointeger(L, 3)) : 0;
    tierInt = std::clamp(tierInt, 0, 2);

    ImGui::OverlayBubbleItem item;
    item.tier               = static_cast<ImGui::OverlayBubbleTier>(tierInt);
    item.title              = lua_isnoneornil(L, 4) ? std::string("FlyWithLua") : LuaOverlayArgToString(L, 4);
    item.show_pointer_notch = true;
    item.clamp_to_canvas    = true;
    item.use_styled_text    = false;

    const int nargs = lua_gettop(L);
    int lineEnd = nargs;

    // Optional trailing options table: bubble(x, y, title, ..., { styled=true, accent="#3b82f6", notch=true, alpha=0.86, max_width=500, clamp=true })
    if (nargs >= 5 && lua_istable(L, nargs)) {
        const int optIdx = nargs;
        auto readOptBool = [&](const char* k1, const char* k2, const char* k3, const char* k4, bool& target) {
            const char* keys[4] = { k1, k2, k3, k4 };
            for (const char* key : keys) {
                if (!key) continue;
                lua_getfield(L, optIdx, key);
                if (!lua_isnil(L, -1)) {
                    target = (lua_toboolean(L, -1) != 0);
                    lua_pop(L, 1);
                    return;
                }
                lua_pop(L, 1);
            }
        };
        auto readOptFloat = [&](const char* k1, const char* k2, float& target) {
            const char* keys[2] = { k1, k2 };
            for (const char* key : keys) {
                if (!key) continue;
                lua_getfield(L, optIdx, key);
                if (lua_isnumber(L, -1)) {
                    target = static_cast<float>(lua_tonumber(L, -1));
                    lua_pop(L, 1);
                    return;
                }
                lua_pop(L, 1);
            }
        };

        readOptBool("styled", "use_styled_text", "rich", "markup", item.use_styled_text);
        readOptBool("notch", "pointer", "show_pointer_notch", nullptr, item.show_pointer_notch);
        readOptBool("clamp", "clamp_to_canvas", nullptr, nullptr, item.clamp_to_canvas);
        readOptFloat("alpha", "bg_alpha", item.bg_alpha);
        readOptFloat("max_width", "max_w", item.max_width);

        // Optional accent color: "#RRGGBB", named token ("blue", "green", "amber", "red", "cyan"), or {r, g, b [, a]}
        const char* accentKeys[2] = { "accent", "accent_color" };
        for (const char* key : accentKeys) {
            lua_getfield(L, optIdx, key);
            if (lua_type(L, -1) == LUA_TSTRING) {
                const char* tok = lua_tostring(L, -1);
                ImVec4 parsed(0.0f, 0.0f, 0.0f, 0.0f);
                if (tok && ImGui::OverlayCanvasDetail::ParseColorToken(tok, parsed)) {
                    item.accent_color = parsed;
                }
                lua_pop(L, 1);
                break;
            } else if (lua_istable(L, -1)) {
                const int tblIdx = lua_gettop(L);
                float c[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                int count = 0;
                for (int ci = 1; ci <= 4; ++ci) {
                    lua_rawgeti(L, tblIdx, ci);
                    if (lua_isnumber(L, -1)) {
                        c[ci - 1] = static_cast<float>(lua_tonumber(L, -1));
                        count = ci;
                    }
                    lua_pop(L, 1);
                }
                if (count >= 3) {
                    item.accent_color = ImVec4(c[0], c[1], c[2], (count >= 4) ? c[3] : 1.0f);
                }
                lua_pop(L, 1);
                break;
            }
            lua_pop(L, 1);
        }

        lineEnd = nargs - 1;
    }

    for (int i = 5; i <= lineEnd; ++i) {
        // Match ipairs({...}) stop-on-first-nil semantics of legacy bubbles.lua.
        if (lua_isnil(L, i)) {
            break;
        }
        item.lines.push_back(LuaOverlayArgToString(L, i));
    }

    float topPx   = 0.0f;
    float rightPx = 0.0f;
    sOverlayWindow->AddBubbleFromScreenPx(xPx, yPx, std::move(item), &topPx, &rightPx);

    lua_pushnumber(L, static_cast<lua_Number>(topPx));
    lua_pushnumber(L, static_cast<lua_Number>(rightPx));
    return 2;
}

} // namespace
#endif // IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H && IMGUI_OVERLAY_CANVAS_H

void beginOverlayImmediateFrame() {
#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
    sInDoEveryDraw = true;
    if (sOverlayWindow) {
        sOverlayWindow->BeginImmediateFrame();
    }
#endif
}

void commitOverlayImmediateFrame() {
#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
    sInDoEveryDraw = false;
    if (sOverlayWindow) {
        sOverlayWindow->CommitImmediateFrame();
    }
#endif
}

void clearOverlayImmediate() {
#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
    sInDoEveryDraw = false;
    if (sOverlayWindow) {
        sOverlayWindow->ClearImmediate();
    }
#endif
}

namespace {

// ImgWindow's constructor activates the newly created ImGuiContext without restoring the
// caller's context. Whenever a window is constructed while another ImGui window is mid-frame
// (e.g. from a Lua imgui builder callback, where prev != nullptr), leaving GImGui pointed at
// the unstarted context causes the next ImGui call to dereference CurrentWindow == nullptr.
// When prev == nullptr (top-level Lua or do_often()), leave the newly created context active
// to match ImGui::CreateContext() and legacy FlyWithLua v2.8.12 behavior so scripts such as
// LandingRate-1.84VR.lua / LandingRate_v2.00.lua can call imgui.PushStyleColor(Col.WindowBg, ...)
// immediately after float_wnd_create().
struct ScopedRestoreImGuiContext {
    ImGuiContext* prev;
    ScopedRestoreImGuiContext() : prev(ImGui::GetCurrentContext()) {}
    ~ScopedRestoreImGuiContext() {
        if (prev != nullptr && ImGui::GetCurrentContext() != prev) {
            ImGui::SetCurrentContext(prev);
        }
    }
    ScopedRestoreImGuiContext(const ScopedRestoreImGuiContext&) = delete;
    ScopedRestoreImGuiContext& operator=(const ScopedRestoreImGuiContext&) = delete;
};

} // namespace

#if defined(IMGUI_DOC_VIEWER_H)
namespace {

bool IsInsideActiveImGuiFrame() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    return (ctx != nullptr && ctx->WithinFrameScope);
}

enum class PendingBuiltInGuideAction {
    None,
    Open,
    Toggle
};

struct SavedBuiltInDocState {
    bool  valid           = false;
    bool  wasVisible      = false;
    bool  hasSimRect      = false;
    int   left            = 0;
    int   top             = 0;
    int   right           = 0;
    int   bottom          = 0;
    float zoom            = 1.0f;
    float lastZoom        = 1.0f;
    int   themeIndex      = 0;
    bool  transparentHud  = true;
    float windowOpacity   = 0.90f;
    float prevOpacity     = 0.90f;
    float scrollY         = 0.0f;
    float savedScrollY    = 0.0f;
    int   activeTocIndex  = 0;
    bool  cursorsEnabled  = true;
};

struct BuiltInGuideSlot {
    const char* prefPrefix  = "";
    const char* title       = "";
    const char* mdRel       = "";
    const char* pdfRel      = "";
    const char* fallbackMd  = "";
    std::shared_ptr<FWLDocWindow> window;
    SavedBuiltInDocState          reloadSnapshot;
    PendingBuiltInGuideAction     pendingAction = PendingBuiltInGuideAction::None;
};

BuiltInGuideSlot s_ReferenceManualSlot = {
    "DocRefManual",
    "FlyWithLua NG+ Reference Manual",
    "Documentation/md/FlyWithLua_Manual_en.md",
    "Documentation/FlyWithLua_Manual_en.pdf",
    "# FlyWithLua NG+ Reference Manual\n\n"
    "> [!WARNING]\n"
    "> `Documentation/md/FlyWithLua_Manual_en.md` was not found inside the FlyWithLua plugin folder.",
    nullptr,
    SavedBuiltInDocState{},
    PendingBuiltInGuideAction::None
};

BuiltInGuideSlot s_LuiGeeGuideSlot = {
    "DocLuiGeeGuide",
    "FlyWithLua LuiGee UX Guide",
    "Documentation/md/FlyWithLua_LuiGee_UX_Guide.md",
    "Documentation/Guides/FlyWithLua_LuiGee_UX_Guide.pdf",
    "# FlyWithLua LuiGee UX Guide\n\n"
    "> [!WARNING]\n"
    "> `Documentation/md/FlyWithLua_LuiGee_UX_Guide.md` was not found inside the FlyWithLua plugin folder.",
    nullptr,
    SavedBuiltInDocState{},
    PendingBuiltInGuideAction::None
};

BuiltInGuideSlot s_ModernXplmGuideSlot = {
    "DocXplmGuide",
    "FlyWithLua Modern XPLM API Guide",
    "Documentation/md/FlyWithLua_Modern_XPLM_API_Guide.md",
    "Documentation/Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf",
    "# FlyWithLua Modern XPLM API Guide\n\n"
    "> [!WARNING]\n"
    "> `Documentation/md/FlyWithLua_Modern_XPLM_API_Guide.md` was not found inside the FlyWithLua plugin folder.",
    nullptr,
    SavedBuiltInDocState{},
    PendingBuiltInGuideAction::None
};

BuiltInGuideSlot s_FontGuideSlot = {
    "DocFontGuide",
    "FlyWithLua Dear ImGui Font Guide",
    "Documentation/md/FlyWithLua_Dear_ImGui_Font_Guide.md",
    "Documentation/Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf",
    "# FlyWithLua Dear ImGui Font Guide\n\n"
    "> [!WARNING]\n"
    "> `Documentation/md/FlyWithLua_Dear_ImGui_Font_Guide.md` was not found inside the FlyWithLua plugin folder.",
    nullptr,
    SavedBuiltInDocState{},
    PendingBuiltInGuideAction::None
};

BuiltInGuideSlot s_SubfoldersGuideSlot = {
    "DocSubfoldersGuide",
    "FlyWithLua Script Subfolders & SkunkCrafts Guide",
    "Documentation/md/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.md",
    "Documentation/Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf",
    "# FlyWithLua Script Subfolders & SkunkCrafts Guide\n\n"
    "> [!WARNING]\n"
    "> `Documentation/md/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.md` was not found inside the FlyWithLua plugin folder.",
    nullptr,
    SavedBuiltInDocState{},
    PendingBuiltInGuideAction::None
};

std::shared_ptr<FWLDocWindow> EnsureBuiltInGuideCreated(BuiltInGuideSlot& slot) {
    if (!ImgWindow::sFontAtlas) {
        return nullptr;
    }
    if (!slot.window) {
        ScopedRestoreImGuiContext ctxGuard;
        slot.window = std::make_shared<FWLDocWindow>(
            slot.title,
            880,
            720,
            xplm_WindowDecorationSelfDecoratedResizable,
            (flywithlua::imgui_mouse_cursors != 0),
            slot.prefPrefix);
        slot.window->SetFallbackMarkdown(slot.fallbackMd);
        if (!slot.window->LoadMarkdownFileWithScriptDir(slot.mdRel, flywithlua::pluginMainDir)) {
            slot.window->LoadMarkdownFile(slot.mdRel);
        }
        slot.window->SetCompanionPdfWithScriptDir(slot.pdfRel, flywithlua::pluginMainDir);
    }
    return slot.window;
}

void ExecuteBuiltInGuideAction(BuiltInGuideSlot& slot, PendingBuiltInGuideAction action) {
    if (action == PendingBuiltInGuideAction::Open) {
        auto wnd = EnsureBuiltInGuideCreated(slot);
        if (wnd) {
            wnd->SetVisible(true);
            wnd->bringToFront();
            SyncBuiltInDocMenuCheckmarks();
        }
    } else if (action == PendingBuiltInGuideAction::Toggle) {
        if (!slot.window || !slot.window->isVisible()) {
            ExecuteBuiltInGuideAction(slot, PendingBuiltInGuideAction::Open);
        } else {
            slot.window->savePersistedDocPrefsNow(true);
            slot.window->SetVisible(false);
            SyncBuiltInDocMenuCheckmarks();
        }
    }
}

void SaveBuiltInGuideSnapshot(BuiltInGuideSlot& slot) {
    slot.reloadSnapshot = SavedBuiltInDocState{};
    if (!slot.window) {
        return;
    }
    slot.reloadSnapshot.valid          = true;
    slot.reloadSnapshot.wasVisible     = slot.window->GetVisible();
    const auto& st                     = slot.window->GetViewerState();
    slot.reloadSnapshot.zoom           = st.viewport.zoom;
    slot.reloadSnapshot.lastZoom       = st.viewport.last_zoom;
    slot.reloadSnapshot.themeIndex     = st.theme_index;
    slot.reloadSnapshot.transparentHud = st.transparent_hud;
    slot.reloadSnapshot.windowOpacity  = st.window_opacity;
    slot.reloadSnapshot.prevOpacity    = st.prev_window_opacity;
    slot.reloadSnapshot.scrollY        = st.last_scroll_y;
    slot.reloadSnapshot.savedScrollY   = st.saved_scroll_y;
    slot.reloadSnapshot.activeTocIndex = st.active_toc_index;
    slot.reloadSnapshot.cursorsEnabled = st.dynamic_cursors_enabled;
    if (slot.window->IsInsideSim()) {
        int l = 0, t = 0, r = 0, b = 0;
        slot.window->GetWindowGeometry(l, t, r, b);
        if (r > l && t > b) {
            slot.reloadSnapshot.hasSimRect = true;
            slot.reloadSnapshot.left       = l;
            slot.reloadSnapshot.top        = t;
            slot.reloadSnapshot.right      = r;
            slot.reloadSnapshot.bottom     = b;
        }
    }
}

void RestoreBuiltInGuideSnapshot(BuiltInGuideSlot& slot) {
    if (!slot.reloadSnapshot.valid) {
        return;
    }
    const SavedBuiltInDocState snap = slot.reloadSnapshot;
    slot.reloadSnapshot = SavedBuiltInDocState{};
    if (!snap.wasVisible) {
        return;
    }
    auto wnd = EnsureBuiltInGuideCreated(slot);
    if (!wnd) {
        return;
    }
    auto& st                   = wnd->GetViewerState();
    st.viewport.last_zoom      = snap.lastZoom;
    st.prev_window_opacity     = snap.prevOpacity;
    st.saved_scroll_y          = snap.savedScrollY;
    st.active_toc_index        = snap.activeTocIndex;
    st.pending_raw_scroll_y    = snap.scrollY;
    st.dynamic_cursors_enabled = snap.cursorsEnabled;
    wnd->setImguiCursorHandling(snap.cursorsEnabled);
    wnd->SetTheme(snap.themeIndex);
    wnd->SetTransparentHud(snap.transparentHud);
    wnd->SetWindowOpacity(snap.windowOpacity);
    wnd->SetZoom(snap.zoom, false);
    wnd->SetCurrentZoomScale(snap.zoom);
    if (snap.hasSimRect && wnd->IsInsideSim()) {
        wnd->SetWindowGeometry(snap.left, snap.top, snap.right, snap.bottom);
    }
    wnd->SetVisible(true);
}

} // namespace
#endif // defined(IMGUI_DOC_VIEWER_H)

bool IsBuiltInReferenceManualVisible() {
#if defined(IMGUI_DOC_VIEWER_H)
    return (s_ReferenceManualSlot.window && s_ReferenceManualSlot.window->isVisible());
#else
    return false;
#endif
}

bool IsBuiltInLuiGeeGuideVisible() {
#if defined(IMGUI_DOC_VIEWER_H)
    return (s_LuiGeeGuideSlot.window && s_LuiGeeGuideSlot.window->isVisible());
#else
    return false;
#endif
}

bool IsBuiltInModernXplmGuideVisible() {
#if defined(IMGUI_DOC_VIEWER_H)
    return (s_ModernXplmGuideSlot.window && s_ModernXplmGuideSlot.window->isVisible());
#else
    return false;
#endif
}

void SyncBuiltInDocMenuCheckmarks() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (flywithlua::FlyWithLuaMenuId && flywithlua::ReferenceManualCheckedPosition >= 0) {
        bool vis = IsBuiltInReferenceManualVisible();
        XPLMCheckMenuItem(
            flywithlua::FlyWithLuaMenuId,
            flywithlua::ReferenceManualCheckedPosition,
            vis ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    }
    if (flywithlua::FlyWithLuaMenuId && flywithlua::LuiGeeGuideCheckedPosition >= 0) {
        bool vis = IsBuiltInLuiGeeGuideVisible();
        XPLMCheckMenuItem(
            flywithlua::FlyWithLuaMenuId,
            flywithlua::LuiGeeGuideCheckedPosition,
            vis ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    }
    if (flywithlua::FlyWithLuaMenuId && flywithlua::ModernXplmGuideCheckedPosition >= 0) {
        bool vis = IsBuiltInModernXplmGuideVisible();
        XPLMCheckMenuItem(
            flywithlua::FlyWithLuaMenuId,
            flywithlua::ModernXplmGuideCheckedPosition,
            vis ? xplm_Menu_Checked : xplm_Menu_Unchecked);
    }
#endif
}

void OpenBuiltInReferenceManual() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_ReferenceManualSlot.pendingAction = PendingBuiltInGuideAction::Open;
        return;
    }
    ExecuteBuiltInGuideAction(s_ReferenceManualSlot, PendingBuiltInGuideAction::Open);
#endif
}

void ToggleBuiltInReferenceManual() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_ReferenceManualSlot.pendingAction = PendingBuiltInGuideAction::Toggle;
        return;
    }
    ExecuteBuiltInGuideAction(s_ReferenceManualSlot, PendingBuiltInGuideAction::Toggle);
#endif
}

void OpenBuiltInLuiGeeGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_LuiGeeGuideSlot.pendingAction = PendingBuiltInGuideAction::Open;
        return;
    }
    ExecuteBuiltInGuideAction(s_LuiGeeGuideSlot, PendingBuiltInGuideAction::Open);
#endif
}

void ToggleBuiltInLuiGeeGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_LuiGeeGuideSlot.pendingAction = PendingBuiltInGuideAction::Toggle;
        return;
    }
    ExecuteBuiltInGuideAction(s_LuiGeeGuideSlot, PendingBuiltInGuideAction::Toggle);
#endif
}

void OpenBuiltInModernXplmGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_ModernXplmGuideSlot.pendingAction = PendingBuiltInGuideAction::Open;
        return;
    }
    ExecuteBuiltInGuideAction(s_ModernXplmGuideSlot, PendingBuiltInGuideAction::Open);
#endif
}

void ToggleBuiltInModernXplmGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_ModernXplmGuideSlot.pendingAction = PendingBuiltInGuideAction::Toggle;
        return;
    }
    ExecuteBuiltInGuideAction(s_ModernXplmGuideSlot, PendingBuiltInGuideAction::Toggle);
#endif
}

void OpenBuiltInFontGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_FontGuideSlot.pendingAction = PendingBuiltInGuideAction::Open;
        return;
    }
    ExecuteBuiltInGuideAction(s_FontGuideSlot, PendingBuiltInGuideAction::Open);
#endif
}

void OpenBuiltInSubfoldersGuide() {
#if defined(IMGUI_DOC_VIEWER_H)
    if (IsInsideActiveImGuiFrame()) {
        s_SubfoldersGuideSlot.pendingAction = PendingBuiltInGuideAction::Open;
        return;
    }
    ExecuteBuiltInGuideAction(s_SubfoldersGuideSlot, PendingBuiltInGuideAction::Open);
#endif
}

bool TryOpenBuiltInGuideForLink(const std::string& rawLink) {
#if defined(IMGUI_DOC_VIEWER_H)
    if (rawLink.empty()) {
        return false;
    }
    if (rawLink.rfind("http://", 0) == 0 ||
        rawLink.rfind("https://", 0) == 0 ||
        rawLink.rfind("mailto:", 0) == 0 ||
        rawLink[0] == '#') {
        return false;
    }

    std::string cleaned = rawLink;
    if (cleaned.rfind("local:", 0) == 0) {
        cleaned = cleaned.substr(6);
    } else if (cleaned.rfind("file://", 0) == 0) {
        cleaned = cleaned.substr(7);
    }
    const size_t cutPos = cleaned.find_first_of("#?");
    if (cutPos != std::string::npos) {
        cleaned = cleaned.substr(0, cutPos);
    }
    std::replace(cleaned.begin(), cleaned.end(), '\\', '/');

    const size_t slashPos = cleaned.find_last_of('/');
    std::string filename = (slashPos != std::string::npos) ? cleaned.substr(slashPos + 1) : cleaned;
    std::transform(filename.begin(), filename.end(), filename.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    const size_t dotPos = filename.find_last_of('.');
    if (dotPos == std::string::npos) {
        return false;
    }
    const std::string ext  = filename.substr(dotPos);
    const std::string stem = filename.substr(0, dotPos);
    if (ext != ".pdf" && ext != ".md") {
        return false;
    }

    if (stem == "flywithlua_manual_en") {
        OpenBuiltInReferenceManual();
        return true;
    }
    if (stem == "flywithlua_luigee_ux_guide") {
        OpenBuiltInLuiGeeGuide();
        return true;
    }
    if (stem == "flywithlua_modern_xplm_api_guide") {
        OpenBuiltInModernXplmGuide();
        return true;
    }
    if (stem == "flywithlua_dear_imgui_font_guide") {
        OpenBuiltInFontGuide();
        return true;
    }
    if (stem == "flywithlua_script_subfolders_and_skunkcrafts_guide") {
        OpenBuiltInSubfoldersGuide();
        return true;
    }
#else
    (void)rawLink;
#endif
    return false;
}

void CloseBuiltInDocWindows() {
#if defined(IMGUI_DOC_VIEWER_H)
    BuiltInGuideSlot* slots[] = {
        &s_ReferenceManualSlot, &s_LuiGeeGuideSlot, &s_ModernXplmGuideSlot,
        &s_FontGuideSlot, &s_SubfoldersGuideSlot
    };
    for (BuiltInGuideSlot* slot : slots) {
        slot->pendingAction = PendingBuiltInGuideAction::None;
        if (slot->window) {
            slot->window->savePersistedDocPrefsNow(true);
            slot->window->SetVisible(false);
            slot->window.reset();
        }
    }
    SyncBuiltInDocMenuCheckmarks();
#endif
}

void SaveAndCloseBuiltInDocWindowsForReload() {
#if defined(IMGUI_DOC_VIEWER_H)
    SaveBuiltInGuideSnapshot(s_ReferenceManualSlot);
    SaveBuiltInGuideSnapshot(s_LuiGeeGuideSlot);
    SaveBuiltInGuideSnapshot(s_ModernXplmGuideSlot);
    SaveBuiltInGuideSnapshot(s_FontGuideSlot);
    SaveBuiltInGuideSnapshot(s_SubfoldersGuideSlot);
    CloseBuiltInDocWindows();
#endif
}

void RestoreBuiltInDocWindowsAfterReload() {
#if defined(IMGUI_DOC_VIEWER_H)
    RestoreBuiltInGuideSnapshot(s_ReferenceManualSlot);
    RestoreBuiltInGuideSnapshot(s_LuiGeeGuideSlot);
    RestoreBuiltInGuideSnapshot(s_ModernXplmGuideSlot);
    RestoreBuiltInGuideSnapshot(s_FontGuideSlot);
    RestoreBuiltInGuideSnapshot(s_SubfoldersGuideSlot);
#endif
}

FloatingWindow* GetValidFloatingWindow(void* ptr) {
    if (!ptr) return nullptr;
    for (const auto& wndPtr : floatingWindows) {
        if (wndPtr.get() == ptr) {
            return wndPtr.get();
        }
    }
    return nullptr;
}

void RegisterManagedFloatingWindow(const std::shared_ptr<FloatingWindow>& wnd) {
    if (wnd) {
        floatingWindows.push_back(wnd);
    }
}

ImTextureID loadImage(const std::string& fileName) {
    int imgWidth, imgHeight, nComps;
    // Always force 4-channel RGBA
    uint8_t *data = stbi_load(fileName.c_str(), &imgWidth, &imgHeight, &nComps, 4);

    if (!data) {
        throw std::runtime_error(std::string("Couldn't load image: ") + stbi_failure_reason());
    }

    // Static unified API - handles Metal, Vulkan, and OpenGL automatically
    ImTextureID id = ImgWindow::CreateTexture(data, imgWidth, imgHeight);
    stbi_image_free(data);

    if (id == (ImTextureID)0) {
        throw std::runtime_error("ImgWindow::CreateTexture failed");
    }

    textureIDs.push_back(id);
    return id;
}

void deleteImage(ImTextureID textureId) {
    if (textureId != (ImTextureID)0) {
        ImgWindow::DeleteTexture(textureId);
        auto it = std::find(textureIDs.begin(), textureIDs.end(), textureId);
        if (it != textureIDs.end()) {
            textureIDs.erase(it);
        }
    }
}

int LuaCreateFloatingWindow(lua_State *L) {
    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) || !lua_isboolean(L, 4)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: wrong arguments given to float_wnd_create.");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    int width = lua_tointeger(L, 1);
    int height = lua_tointeger(L, 2);
    int decoration = lua_tointeger(L, 3);
    bool withImgui = lua_toboolean(L, 4);

    std::shared_ptr<FloatingWindow> wnd;

    try {
        if (withImgui) {
            ScopedRestoreImGuiContext ctxGuard;
            auto fwlWnd = std::make_shared<FlyWithLuaWindow>(width, height, decoration);
            // Allow optional 5th argument to explicitly override mouse cursor handling
            if (lua_gettop(L) >= 5 && (lua_isboolean(L, 5) || lua_isnumber(L, 5))) {
                bool enable_cursors = lua_isboolean(L, 5) ? (lua_toboolean(L, 5) != 0) : (lua_tointeger(L, 5) != 0);
                fwlWnd->setImguiCursorHandling(enable_cursors);
            }
            wnd = fwlWnd;
        } else {
            wnd = std::make_shared<LegacyFloatingWindow>(width, height, decoration);
        }
        floatingWindows.push_back(wnd);
        lua_pushlightuserdata(L, wnd.get());
        return 1;
    } catch (const std::exception &e) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Couldn't create floating window");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }
}

static bool IsWindowHandleArg(lua_State *L, int idx) {
    if (lua_islightuserdata(L, idx)) return true;
    if (lua_istable(L, idx)) {
        lua_getfield(L, idx, "_ptr");
        const bool ok = lua_islightuserdata(L, -1);
        lua_pop(L, 1);
        return ok;
    }
    return false;
}

int LuaDestroyFloatingWindow(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: wrong arguments given to float_wnd_destroy.");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    for (auto wndPtr: floatingWindows) {
        if (wndPtr.get() == wnd) {
            // this will lead to actual destruction in the flightloop callback
            if (auto *lgWnd = dynamic_cast<FWLLuiGeeWindow *>(wnd)) {
                lgWnd->markDestroyedFromLua();
            } else {
                wndPtr->setIsCmdVisible(1);
                wndPtr->setVisible(false);
            }
        }
    }

    return 0;
}

int LuaSetFloatingWindowTitle(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isstring(L, 2)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_title");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (wnd) {
        wnd->setTitle(lua_tostring(L, 2));
    }

    return 0;
}


// ImGui font management for FlyWithLua scripts.
// Supports both named fonts (e.g. imgui.PushFont("Roboto-Regular-16") or imgui.PushFont("Roboto-Regular", 16))
// and legacy 1-based indices (1..9) for 100% backward compatibility.
int LuaImguiPushFont(lua_State *L) {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx == nullptr || !ctx->WithinFrameScope || ctx->CurrentWindow == nullptr) {
        return luaL_error(L, "imgui.PushFont() must be called inside a window draw callback (on_build / float_wnd_set_imgui_builder) -- wrap it in create_luigee_window({ on_build = function() ... end }) to test in the console");
    }
    int num_args = lua_gettop(L);
    if (num_args < 1) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PushFont called without arguments, using default font.");
        ImFont* def = flywithlua::GetDefaultFont();
        if (def != nullptr) {
            ImGui::PushFont(def, def->LegacySize);
        } else {
            ImGui::PushFont(nullptr, 0.0f);
        }
        return 0;
    }

    ImFont* target_font = nullptr;
    float font_size = 0.0f;

    if (num_args >= 2 && lua_isnumber(L, 2)) {
        font_size = static_cast<float>(lua_tonumber(L, 2));
    }

    int arg1_type = lua_type(L, 1);
    if (arg1_type == LUA_TNUMBER) {
        int font_number = static_cast<int>(lua_tointeger(L, 1));
        target_font = flywithlua::GetFontByIndex(font_number);
        if (target_font == nullptr) {
            flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PushFont: Invalid font index " + std::to_string(font_number) + ", falling back to default font.");
            target_font = flywithlua::GetDefaultFont();
        }
    } else if (arg1_type == LUA_TSTRING) {
        std::string font_name = lua_tostring(L, 1);
        if (font_size > 0.0f) {
            std::string compound_key = font_name + "-" + std::to_string(static_cast<int>(font_size));
            target_font = flywithlua::GetFontByName(compound_key);
        }
        if (target_font == nullptr) {
            target_font = flywithlua::GetFontByName(font_name);
        }
        if (target_font == nullptr) {
            // If no explicit size was given, check if font_name ends with -<size> (e.g. "Roboto-Light-20")
            if (font_size <= 0.0f) {
                size_t dash = font_name.rfind('-');
                if (dash != std::string::npos && dash + 1 < font_name.size()) {
                    try {
                        font_size = std::stof(font_name.substr(dash + 1));
                    } catch (...) {}
                }
            }

            target_font = flywithlua::GetDefaultFont();
            if (font_size > 0.0f) {
                flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PushFont: Font '" + font_name + "' not found, falling back to default font @ " + std::to_string(static_cast<int>(font_size)) + "px.");
            } else {
                flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PushFont: Font '" + font_name + "' not found, falling back to default font.");
            }
        }
    } else {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PushFont expected font name (string) or index (number), falling back to default font.");
        target_font = flywithlua::GetDefaultFont();
    }

    if (target_font != nullptr) {
        if (font_size > 0.0f) {
            ImGui::PushFont(target_font, font_size);
        } else {
            ImGui::PushFont(target_font, target_font->LegacySize);
        }
    } else {
        ImGui::PushFont(nullptr, 0.0f);
    }

    return 0;
}

int LuaImguiPopFont(lua_State *L) {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx == nullptr || !ctx->WithinFrameScope || ctx->CurrentWindow == nullptr) {
        return luaL_error(L, "imgui.PopFont() must be called inside a window draw callback (on_build / float_wnd_set_imgui_builder) -- wrap it in create_luigee_window({ on_build = function() ... end }) to test in the console");
    }
    if (ctx->FontStack.Size > 0) {
        ImGui::PopFont();
    } else {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Warning: imgui.PopFont called with empty font stack.");
    }
    return 0;
}

int LuaImguiGetFontList(lua_State *L) {
    lua_newtable(L);
    int idx = 1;
    for (const auto& name : flywithlua::GetRegisteredFontNames()) {
        lua_pushstring(L, name.c_str());
        lua_rawseti(L, -2, idx++);
    }
    return 1;
}


int LuaSetFloatingWindowPosition(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_position");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (wnd) {
        wnd->setPosition(lua_tonumber(L, 2), lua_tonumber(L, 3));
    }

    return 0;
}

int LuaLoadFloatinWindowImage(lua_State *L) {
    if (!lua_isstring(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_load_image");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    std::string name = lua_tostring(L, 1);
    try {
        ImTextureID id = loadImage(name);
        lua_pushinteger(L, (lua_Integer)(intptr_t)id);
        return 1;
    } catch (const std::exception &e) {
        std::string err = std::string("FlyWithLua Error: Couldn't load image: ") + e.what() + " in " + name;
        flywithlua::logMsg(logToDevCon, err);
        lua_pushstring(flywithlua::FWLLua, err.c_str());
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }
}

int LuaDeleteFloatingWindowImage(lua_State *L) {
    if (!lua_isnumber(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_delete_image");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    ImTextureID id = (ImTextureID)(intptr_t)lua_tointeger(L, 1);
    deleteImage(id);
    return 0;
}

/**
 * Set floating window drawing function from Lua.
 *
 * See LuaSetImguiBuilder for details about CallbackProvider.
 *
 * @param wnd Pointer to a FloatingWindow instance.
 * @param on_draw_provider A lambda, which returns the actual on_draw handler from Lua.
 */
void LuaSetOnDrawCallback(sol::light<FloatingWindow> wnd, CallbackProvider const& on_draw_provider) {
    static_cast<FloatingWindow*>(wnd)->setDrawCallback([on_draw_provider] (FloatingWindow &fwnd) {
        if (!flywithlua::LuaIsRunning)  {
            return;
        }

        XPLMWindowID window = fwnd.getXWindow();

        int left, top, right, bottom;
        XPLMGetWindowGeometry(window, &left, &top, &right, &bottom);

        XPLMSetGraphicsState(0, 0, 0, 1, 1, 0, 0);

        flywithlua::WeAreNotInDrawingState = false;
        flywithlua::CopyDataRefsToLua();

        auto on_draw = on_draw_provider();
        if (!on_draw) {
            flywithlua::panic("FlyWithLua Error: invalid or nil window builder passed to float_wnd_set_ondraw");
            // Need to find a way for this to work when we are using sol.
            // FindAndQuarantine (L);
            return;
        }
        auto result = on_draw(sol::light<FloatingWindow>(fwnd), left, bottom);
        if (!result.valid()) {
            sol::error err = result;
            flywithlua::panic(err.what());
        }

        flywithlua::CopyDataRefsToXPlane();
        flywithlua::WeAreNotInDrawingState = true;
    });
}

int LuaGetXPLMWindowHandle(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_get_xplm_handle.");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushnil(L);
        return 1;
    }
    XPLMWindowID window = wnd->getXWindow();
    lua_pushlightuserdata(L, window);
    return 1;
}

int LuaGetFloatingWindowDimensions(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_get_dimensions");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushnumber(L, 0);
        lua_pushnumber(L, 0);
        return 2;
    }
    auto xwnd = wnd->getXWindow();

    int left, top, right, bottom;
    XPLMGetWindowGeometry(xwnd, &left, &top, &right, &bottom);

    lua_pushnumber(L, right - left);
    lua_pushnumber(L, top - bottom);

    return 2;
}

int LuaFloatingWindowGetVisible(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_get_visible");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushboolean(L, false);
        return 1;
    }

    lua_pushboolean(L, wnd->isVisible());

    return 1;
}

int LuaFloatingWindowSetVisible(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || (!lua_isnumber(L, 2) && !lua_isboolean(L, 2))) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_visible");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        return 0;
    }

    bool visible = false;
    int cmdVal = 0;
    if (lua_isboolean(L, 2)) {
        visible = (lua_toboolean(L, 2) != 0);
        cmdVal = visible ? 1 : 0;
    } else {
        cmdVal = static_cast<int>(lua_tointeger(L, 2));
        visible = (cmdVal != 0);
    }

    wnd->setIsCmdVisible(cmdVal);
    wnd->setVisible(visible);

    return 0;
}

int LuaFloatingWindowIsPopped(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_is_popped");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushboolean(L, false);
        return 1;
    }

    lua_pushboolean(L, wnd->isPopped());

    return 1;
}

int LuaFloatingWindowIsFront(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_is_front");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushboolean(L, false);
        return 1;
    }

    lua_pushboolean(L, wnd->isFront());

    return 1;
}

int LuaFloatingWindowBringToFront(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_bring_to_front");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        return 0;
    }

    wnd->bringToFront();

    return 0;
}

int LuaFloatingWindowIsVR(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_is_vr");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushboolean(L, false);
        return 1;
    }

    lua_pushboolean(L, wnd->isVR());

    return 1;
}

int LuaSetFloatingWindowResizingLimits(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) || !lua_isnumber(L, 4) || !lua_isnumber(L, 5)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_resizing_limits");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        return 0;
    }

    wnd->setResizingLimits(lua_tonumber(L, 2), lua_tonumber(L, 3), lua_tonumber(L, 4), lua_tonumber(L, 5));

    return 0;
}

int LuaSetFloatingWindowPositioningMode(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_positioning_mode");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        return 0;
    }

    wnd->setPositioningMode(lua_tonumber(L, 2), lua_tonumber(L, 3));

    return 0;
}

int LuaSetFloatingWindowGravity(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) || !lua_isnumber(L, 4) || !lua_isnumber(L, 5)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_gravity");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        return 0;
    }

    wnd->setGravity(lua_tonumber(L, 2), lua_tonumber(L, 3), lua_tonumber(L, 4), lua_tonumber(L, 5));

    return 0;
}

int LuaGetFloatingWindowGeometry(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Can't execute float_wnd_get_geometry");
        FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushnumber(L, 0);
        lua_pushnumber(L, 0);
        lua_pushnumber(L, 0);
        lua_pushnumber(L, 0);
        return 4;
    }

    XPLMWindowID window = wnd->getXWindow();

    // For VR: gLeft = Width; gTop = Height
    int gLeft, gTop, gRight,gBottom;

    if (wnd->isVR()) {
        XPLMGetWindowGeometryVR(window, &gLeft, &gTop);
    } else if (wnd->isPopped()) {
        XPLMGetWindowGeometryOS(window, &gLeft, &gTop, &gRight, &gBottom);
    } else {
        XPLMGetWindowGeometry(window, &gLeft, &gTop, &gRight, &gBottom);
    }

    lua_pushnumber(L, gLeft);
    lua_pushnumber(L, gTop);

    if (wnd->isVR()) {
        return 2;
    }

    lua_pushnumber(L, gRight);
    lua_pushnumber(L, gBottom);

    return 4;
}

int LuaSetFloatingWindowGeometry(lua_State *L) {

    if (IsWindowHandleArg(L, 1)) {

        FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
        if (wnd) {
            if (wnd->isVR() && lua_isnumber(L, 2) && lua_isnumber(L, 3)) {
                wnd->setWindowGeometryVR(lua_tonumber(L, 2), lua_tonumber(L, 3));
                return 0;
            } else if (lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isnumber(L, 4) && lua_isnumber(L, 5)) {
                if (wnd->isPopped()) {
                    wnd->setWindowGeometryOS(lua_tonumber(L, 2), lua_tonumber(L, 3), lua_tonumber(L, 4), lua_tonumber(L, 5));
                } else {
                    wnd->setWindowGeometry(lua_tonumber(L, 2), lua_tonumber(L, 3), lua_tonumber(L, 4), lua_tonumber(L, 5));
                }
                return 0;
            }
        } else {
            return 0;
        }
    }

    flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_geometry");
    FindAndQuarantine (L);
    flywithlua::LuaIsRunning = false;
    return 0;
}

int LuaFloatingWindowSetImguiCursorHandling(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || (!lua_isboolean(L, 2) && !lua_isnumber(L, 2))) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_imgui_cursor_handling");
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) return 0;

    bool enable = false;
    if (lua_isboolean(L, 2)) {
        enable = (lua_toboolean(L, 2) != 0);
    } else {
        enable = (lua_tointeger(L, 2) != 0);
    }

    if (auto *lgWnd = dynamic_cast<FWLLuiGeeWindow *>(wnd)) {
        lgWnd->setLuiGeeCursors(enable);
    } else if (auto *fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd)) {
        fwlWnd->setImguiCursorHandling(enable);
    }
    return 0;
}

int LuaFloatingWindowGetImguiCursorHandling(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_get_imgui_cursor_handling");
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        lua_pushboolean(L, false);
        return 1;
    }

    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (fwlWnd) {
        lua_pushboolean(L, fwlWnd->getImguiCursorHandling());
    } else {
        lua_pushboolean(L, false);
    }
    return 1;
}

int LuaFloatingWindowSetScrolling(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || (!lua_isboolean(L, 2) && !lua_isnumber(L, 2))) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_scrolling");
        return 0;
    }

    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) return 0;

    bool enable = false;
    if (lua_isboolean(L, 2)) {
        enable = (lua_toboolean(L, 2) != 0);
    } else {
        enable = (lua_tointeger(L, 2) != 0);
    }

    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (fwlWnd) {
        fwlWnd->setScrollingAllowed(enable);
    }
    return 0;
}

int LuaFloatingWindowSetDragArea(lua_State *L) {
    if (!IsWindowHandleArg(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) ||
        !lua_isnumber(L, 4) || !lua_isnumber(L, 5)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_drag_area");
        return 0;
    }
    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (fwlWnd) {
        fwlWnd->SetWindowDragArea(
            static_cast<int>(lua_tointeger(L, 2)),
            static_cast<int>(lua_tointeger(L, 3)),
            static_cast<int>(lua_tointeger(L, 4)),
            static_cast<int>(lua_tointeger(L, 5)));
    }
    return 0;
}

int LuaFloatingWindowClearDragArea(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_clear_drag_area");
        return 0;
    }
    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (fwlWnd) {
        fwlWnd->ClearWindowDragArea();
    }
    return 0;
}

int LuaFloatingWindowIsMoving(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        lua_pushboolean(L, false);
        return 1;
    }
    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    lua_pushboolean(L, fwlWnd ? fwlWnd->IsWindowMoving() : false);
    return 1;
}

// Configure live Glass translucency vs. 100% solid opaque mode for self-decorated (decoration=2/3)
// ImGui windows. Applied cleanly in FlyWithLuaWindow::beforeBegin() before ImGui::Begin() so
// theme switches never bleed through when Glass is OFF or when popped out into an OS window.
// Usage: float_wnd_set_glass(wnd, enabled [, opacity_0_to_1_or_10_to_100])
int LuaFloatingWindowSetGlass(lua_State *L) {
    if (!IsWindowHandleArg(L, 1)) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_set_glass");
        return 0;
    }
    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (auto *lgWnd = dynamic_cast<FWLLuiGeeWindow *>(wnd)) {
        const bool enabled = (lua_gettop(L) >= 2 && !lua_isnil(L, 2)) ? (lua_toboolean(L, 2) != 0) : false;
        const bool hasOp = (lua_gettop(L) >= 3 && lua_isnumber(L, 3));
        const float op = hasOp ? static_cast<float>(lua_tonumber(L, 3)) : lgWnd->getLuiGeeOpacity();
        lgWnd->setLuiGeeGlass(enabled, op, hasOp);
        return 0;
    }
    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (!fwlWnd) return 0;

    const bool enabled = (lua_gettop(L) >= 2 && !lua_isnil(L, 2)) ? (lua_toboolean(L, 2) != 0) : false;
    float opacity = fwlWnd->getGlassOpacity();
    if (lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
        opacity = static_cast<float>(lua_tonumber(L, 3));
    }
    fwlWnd->setGlassMode(enabled, opacity);
    return 0;
}

namespace {
struct ActiveLuaChromeFrame {
    FlyWithLuaWindow* wnd = nullptr;
    bool showPopOut = true;
    bool isNoOp = false;
    float padX = 8.0f;
    float topRowY = 8.0f;
};
std::vector<ActiveLuaChromeFrame> gActiveLuaChromeStack;
} // namespace

float GetActiveLuaChromeTopRightInset() {
    if (!gActiveLuaChromeStack.empty()) {
        const ActiveLuaChromeFrame& frame = gActiveLuaChromeStack.back();
        if (frame.wnd && frame.showPopOut && frame.wnd->IsPoppedOut() && !frame.wnd->IsInVR()) {
            // Reserve space for the 24px [Pop-In / Dock] button drawn by LuaFloatingWindowEndChromeBody + 6px gap.
            return 30.0f;
        }
    }
    return 0.0f;
}

// Draws FlyWithLua's sleek self-decorated Row-1 chrome bar ([X] Close | Left-Drag Bar + Title | [Pop-Out])
// for decoration=3 (xplm_WindowDecorationSelfDecoratedResizable) glass windows and opens a cleanly inset,
// transparent inner child body so ImGuiCol_WindowBg.w controls live glass transparency over X-Plane.
// Automatically hides Row 1 when popped out or in VR, and draws a top-right [Pop-In / Dock] button
// in float_wnd_end_chrome_body() when popped out into an OS window.
int LuaFloatingWindowBeginChromeBody(lua_State *L) {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx == nullptr || !ctx->WithinFrameScope || ctx->CurrentWindow == nullptr) {
        return luaL_error(L, "float_wnd_begin_chrome_body() must be called inside a window draw callback (float_wnd_set_imgui_builder)");
    }
    FloatingWindow *wnd = UnwrapFloatingWindowFromLua(L, 1);
    if (!wnd) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua Error: Wrong parameters passed to float_wnd_begin_chrome_body");
        lua_pushboolean(L, false);
        return 1;
    }
    auto fwlWnd = dynamic_cast<FlyWithLuaWindow *>(wnd);
    if (!fwlWnd) {
        lua_pushboolean(L, false);
        return 1;
    }
    if (fwlWnd->isLuiGeeManaged()) {
        // LuiGee managed windows already render chrome automatically -- behave as a safe no-op!
        gActiveLuaChromeStack.push_back(ActiveLuaChromeFrame{fwlWnd, false, true, 0.0f, 0.0f});
        lua_pushboolean(L, true);
        return 1;
    }

    const char* title = (lua_gettop(L) >= 2 && lua_type(L, 2) == LUA_TSTRING) ? lua_tostring(L, 2) : nullptr;
    const bool showPopOut = (lua_gettop(L) >= 3 && !lua_isnil(L, 3)) ? (lua_toboolean(L, 3) != 0) : true;
    if (title && title[0] != '\0' && fwlWnd->getSavedTitle() != title) {
        fwlWnd->setTitle(title);
    }

    const bool inVR = fwlWnd->IsInVR();
    const bool inSimSelfResizable =
        fwlWnd->IsInsideSim() && (fwlWnd->GetWindowDecoration() == xplm_WindowDecorationSelfDecoratedResizable);
    // Self-decorated windows get no native titlebar or [X] in VR either -- render Row 1 in VR too!
    const bool showDragBar = fwlWnd->IsSelfDecorated() && !fwlWnd->IsPoppedOut();
    const bool showPopBtn = showPopOut && !inVR;

    const float winW = ImGui::GetWindowWidth();
    const float padX = (std::max)(inSimSelfResizable ? 17.0f : 8.0f, ImGui::GetStyle().WindowPadding.x);
    const float topBarY = inSimSelfResizable ? 6.0f : 4.0f;
    const float barItemH = 18.0f;

    ImGui::PushID("##FWLLuaChrome");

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
        if (ImGui::ButtonLink("X##LuaChromeClose", ImVec2(closeW, barItemH))) {
            fwlWnd->setVisible(false);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        ImGui::TimedTooltip::TextMD("Close window.");

        // Pop-Out icon button (far right, 2D in-sim only)
        if (showPopBtn) {
            ImGui::SetCursorPos(ImVec2((std::max)(padX + closeW + 24.0f, winW - padX - popW), topBarY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LuaChromePop", ImVec2(popW, barItemH))) {
                fwlWnd->requestPendingPositionMode(xplm_WindowPopOut);
            }
            const ImVec2 bMin = ImGui::GetItemRectMin();
            const ImVec2 bMax = ImGui::GetItemRectMax();
            const bool popHov = ImGui::IsItemHovered();
            const ImU32 glyphCol = popHov ? IM_COL32(255, 255, 255, 255) : ImGui::GetColorU32(ImGuiCol_Text);
            const float bw = bMax.x - bMin.x;
            const float bh = bMax.y - bMin.y;
            const float iconSz = (std::min)(bw, bh) * 0.60f;
            const float x0 = bMin.x + (bw - iconSz) * 0.5f;
            const float y0 = bMin.y + (bh - iconSz) * 0.5f;
            const float x1 = x0 + iconSz;
            const float y1 = y0 + iconSz;
            dl->AddRect(ImVec2(x0, y0 + iconSz * 0.25f), ImVec2(x1 - iconSz * 0.25f, y1), glyphCol, 1.0f, 1.4f, ImDrawFlags_None);
            dl->AddRectFilled(ImVec2(x0 + iconSz * 0.35f, y0), ImVec2(x1, y1 - iconSz * 0.35f), ImGui::GetColorU32(ImGuiCol_WindowBg), 1.0f);
            dl->AddRect(ImVec2(x0 + iconSz * 0.35f, y0), ImVec2(x1, y1 - iconSz * 0.35f), glyphCol, 1.0f, 1.4f, ImDrawFlags_None);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Pop Out Window**\n\nDetach into a separate OS desktop window.");
        }

        // Full-width title bar (also acts as left-drag bar in 2D in-sim; VR uses native 3D handle)
        const int dragL = static_cast<int>(padX + closeW + 6.0f);
        const int dragR = static_cast<int>((std::max)(static_cast<float>(dragL + 24),
                                                      winW - padX - (showPopBtn ? (popW + 6.0f) : 0.0f)));
        const int dragT = static_cast<int>(topBarY);
        const int dragB = static_cast<int>(topBarY + barItemH);
        if (!inVR) {
            fwlWnd->SetWindowDragArea(dragL, dragT, dragR, dragB);
        } else {
            fwlWnd->ClearWindowDragArea();
        }

        const ImVec2 stripMin(winPos.x + static_cast<float>(dragL), winPos.y + topBarY);
        const ImVec2 stripMax(winPos.x + static_cast<float>(dragR), winPos.y + topBarY + barItemH);
        const bool dragHovered = !inVR && ImGui::IsMouseHoveringRect(stripMin, stripMax) && !fwlWnd->IsWindowMoving();
        const bool dragActive = !inVR && fwlWnd->IsWindowMoving();

        const ImVec4 textCol4 = ImGui::GetStyleColorVec4(ImGuiCol_Text);
        const bool isLightBg = (ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).x +
                                ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).y +
                                ImGui::GetStyleColorVec4(ImGuiCol_WindowBg).z) > 1.5f;
        const ImU32 trackCol = isLightBg
                                   ? ((dragHovered || dragActive) ? IM_COL32(0, 0, 0, 26) : IM_COL32(0, 0, 0, 12))
                                   : ((dragHovered || dragActive) ? IM_COL32(255, 255, 255, 18) : IM_COL32(255, 255, 255, 7));
        dl->AddRectFilled(stripMin, stripMax, trackCol, 3.0f);

        const float midX = 0.5f * (stripMin.x + stripMax.x);
        const float midY = 0.5f * (stripMin.y + stripMax.y);
        if (title && title[0] != '\0') {
            ImFont* barFont = flywithlua::GetFontByName("RobotoMono-Regular-13");
            if (!barFont) barFont = ImGui::GetDefaultFont();
            if (!barFont) barFont = ImGui::GetFont();
            const float fSz = barFont ? barFont->LegacySize : ImGui::GetFontSize();
            const ImVec2 tSz = barFont->CalcTextSizeA(fSz, FLT_MAX, 0.0f, title);
            const float tx = (std::max)(stripMin.x + 8.0f, midX - 0.5f * tSz.x);
            const float ty = midY - 0.5f * tSz.y;
            const ImU32 tCol = ImGui::GetColorU32(ImVec4(textCol4.x, textCol4.y, textCol4.z, dragActive ? 0.96f : (dragHovered ? 0.92f : 0.78f)));
            dl->PushClipRect(stripMin, stripMax, true);
            dl->AddText(barFont, fSz, ImVec2(tx, ty), tCol, title);
            dl->PopClipRect();
        } else {
            const float pillHalfW = (std::min)(36.0f, 0.35f * (stripMax.x - stripMin.x));
            const ImU32 pillCol = isLightBg
                                      ? (dragActive ? IM_COL32(0, 0, 0, 140) : (dragHovered ? IM_COL32(0, 0, 0, 100) : IM_COL32(0, 0, 0, 50)))
                                      : (dragActive ? IM_COL32(255, 255, 255, 130) : (dragHovered ? IM_COL32(255, 255, 255, 95) : IM_COL32(255, 255, 255, 45)));
            dl->AddRectFilled(ImVec2(midX - pillHalfW, midY - 1.75f), ImVec2(midX + pillHalfW, midY + 1.75f), pillCol, 2.0f);
        }

        if (dragHovered || dragActive) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        }
        ImGui::TimedTooltip::TextMDProxy(
            ImGui::GetID("##LuaChromeDragBar"),
            dragHovered,
            "**Window Drag Bar**\n\n"
            "Left-drag anywhere along this top bar to move the window.\n\n"
            "<icon info color=#1E64B4 /> **Tip:** You can also **right-drag anywhere** inside any FlyWithLua window to move it!");
    } else {
        fwlWnd->ClearWindowDragArea();
    }

    // Keep content directly inside the host window (no nested BeginChild) so widgets like
    // ImGui::ShowImGeeDemoContent() see the full host window rect for edge-to-edge backdrops.
    const float bodyStartY = showDragBar ? (topBarY + barItemH + 6.0f) : ImGui::GetStyle().WindowPadding.y;
    gActiveLuaChromeStack.push_back(ActiveLuaChromeFrame{fwlWnd, showPopOut, false, padX, bodyStartY});
    ImGui::SetCursorPos(ImVec2(padX, bodyStartY));
    lua_pushboolean(L, true);
    return 1;
}

int LuaFloatingWindowEndChromeBody(lua_State *L) {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx == nullptr || !ctx->WithinFrameScope || ctx->CurrentWindow == nullptr) {
        return luaL_error(L, "float_wnd_end_chrome_body() must be called inside a window draw callback (float_wnd_set_imgui_builder)");
    }
    if (!gActiveLuaChromeStack.empty()) {
        const ActiveLuaChromeFrame frame = gActiveLuaChromeStack.back();
        gActiveLuaChromeStack.pop_back();
        if (frame.isNoOp) {
            return 0;
        }

        // When popped out into a native OS window, Row 1 is hidden so draw a compact top-right
        // [Pop-In / Dock] vector button aligned with the first content row (e.g. Showcase top bar).
        if (frame.wnd && frame.showPopOut && frame.wnd->IsPoppedOut() && !frame.wnd->IsInVR()) {
            const float winW = ImGui::GetWindowWidth();
            const float dockW = 24.0f;
            const float dockH = (std::max)(22.0f, ImGui::GetFrameHeight());
            ImGui::SetCursorPos(ImVec2((std::max)(frame.padX, winW - frame.padX - dockW), frame.topRowY));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));
            if (ImGui::ButtonLink("##LuaChromeDock", ImVec2(dockW, dockH))) {
                frame.wnd->requestPendingPositionMode(xplm_WindowPositionFree);
            }
            const ImVec2 bMin = ImGui::GetItemRectMin();
            const ImVec2 bMax = ImGui::GetItemRectMax();
            const bool dockHov = ImGui::IsItemHovered();
            const ImU32 glyphCol = dockHov
                ? IM_COL32(255, 255, 255, 255)
                : ImGui::GetColorU32(ImGuiCol_Text);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float cx = 0.5f * (bMin.x + bMax.x);
            const float cy = 0.5f * (bMin.y + bMax.y);
            const float s = (std::min)(bMax.x - bMin.x, bMax.y - bMin.y) * 0.32f;
            // Dock-in vector glyph: box with inward bottom-left arrow (matches FWLWindowChrome)
            dl->AddRect(ImVec2(cx - s * 1.05f, cy - s * 1.05f), ImVec2(cx + s * 1.05f, cy + s * 1.05f), glyphCol, 1.0f, 1.25f, ImDrawFlags_None);
            dl->AddLine(ImVec2(cx + s * 0.65f, cy - s * 0.65f), ImVec2(cx - s * 0.45f, cy + s * 0.45f), glyphCol, 1.4f);
            dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx + s * 0.20f, cy + s * 0.45f), glyphCol, 1.4f);
            dl->AddLine(ImVec2(cx - s * 0.45f, cy + s * 0.45f), ImVec2(cx - s * 0.45f, cy - s * 0.20f), glyphCol, 1.4f);
            ImGui::PopStyleVar();
            ImGui::TimedTooltip::TextMD("**Pop In / Dock Window**\n\nReturn this window inside the X-Plane viewport.");
        }
    }
    ImGui::PopID();
    return 0;
}

/**
 * Set floating window mouse handler from Lua.
 *
 * See LuaSetImguiBuilder for details about CallbackProvider.
 *
 * @param fwnd Pointer to a FloatingWindow instance.
 * @param on_click_provider A lambda, which returns the actual on_click handler from Lua.
 */
void LuaSetOnClickCallback(sol::light<FloatingWindow> fwnd, CallbackProvider const& on_click_provider) {
    static_cast<FloatingWindow*>(fwnd)->setClickCallback([on_click_provider] (FloatingWindow &targetWnd, int x, int y, XPLMMouseStatus status) {
        if (!flywithlua::LuaIsRunning)  {
            return;
        }

        XPLMWindowID window = targetWnd.getXWindow();

        auto on_click = on_click_provider();
        if (!on_click) {
            flywithlua::panic("FlyWithLua Error: invalid or nil window builder passed to float_wnd_set_onclick\n"
                              "FlyWithLua Error: check to see if float_wnd_set_onclick function is defined");
            // Need to find a way for this to work when we are using sol.
            // FindAndQuarantine (L);
            return;
        }

        int left, top, right, bottom;
        XPLMGetWindowGeometry(window, &left, &top, &right, &bottom);

        flywithlua::CopyDataRefsToLua();

        auto result = on_click(sol::light<FloatingWindow>(targetWnd), x - left, y - bottom, status);
        if (!result.valid()) {
            sol::error err = result;
            flywithlua::panic(err.what());
        }

        flywithlua::CopyDataRefsToXPlane();
    });
}

/**
 * Set floating window close event handler from Lua.
 *
 * See LuaSetImguiBuilder for details about CallbackProvider.
 *
 * @param fwnd Pointer to a FloatingWindow instance.
 * @param on_close_provider A lambda, which returns the actual on_close handler from Lua.
 */
void LuaSetOnCloseCallback(sol::light<FloatingWindow> fwnd, CallbackProvider const& on_close_provider) {
    static_cast<FloatingWindow*>(fwnd)->setCloseCallback([on_close_provider] (FloatingWindow &targetWnd) {
        if (!flywithlua::LuaIsRunning)  {
            return;
        }

        XPLMWindowID window = targetWnd.getXWindow();

        auto on_close = on_close_provider();
        if (!on_close) {
            flywithlua::panic("FlyWithLua Error: invalid or nil window builder passed to float_wnd_set_onclose\n"
                              "FlyWithLua Error: check to see if float_wnd_set_onclose function is defined");
            // Need to find a way for this to work when we are using sol.
            // FindAndQuarantine (L);
            return;
        }

        flywithlua::CopyDataRefsToLua();

        auto result = on_close(sol::light<FloatingWindow>(targetWnd));
        if (!result.valid()) {
            sol::error err = result;
            flywithlua::panic(err.what());
        }

        flywithlua::CopyDataRefsToXPlane();
    });
}

/**
 * Set ImGUI window builder from lua.
 *
 * This function accepts builder_provider instead of builder directly to allow callback-time resolution of the builder.
 * This is mostly useful when builder function is specified by name and float_wnd_set_imgui_builder() is called before
 * the function is actually defined in Lua. However, by the time builder callback is called, the function is defined and
 * builder_provider will be able to correctly discover it.
 *
 * Note: this builder_provider trick wouldn't be necessary if we only allowed passing builder by reference. If this ever
 * becomes the case, this could should be simplified.
 *
 * @param fwnd Pointer to an instance of ImGUIWindow to set builder for.
 * @param builder_provider A lambda, which returns the actual window builder from Lua.
 */
void LuaSetImguiBuilder(sol::light<FloatingWindow> fwnd, CallbackProvider const& builder_provider) {
    auto* wnd = dynamic_cast<FlyWithLuaWindow*>(static_cast<FloatingWindow*>(fwnd));
    if (!wnd) {
        flywithlua::panic("FlyWithLua Error: Wrong window type passed to float_wnd_set_imgui_builder");
        return;
    }

    wnd->setBuildCallback([builder_provider] (FlyWithLuaWindow& iwnd) {
        if (!flywithlua::LuaIsRunning)  {
            return;
        }

        // Obtain window builder and make sure it is a valid function (otherwise conversion to sol::protected_function
        // will fail).
        auto builder = builder_provider();
        if (!builder) {
            flywithlua::panic("FlyWithLua Error: invalid or nil window builder passed to float_wnd_set_imgui_builder");
            // Need to find a way for this to work when we are using sol.
            // FindAndQuarantine (L);
            return;
        }

        // Lazily resolve the owning script directory from the builder closure's Lua debug info (@.../Scripts/Subfolder/Script.lua)
        // since FlyWithLua resets global SCRIPT_DIRECTORY back to root Scripts/ after boot.
        if (iwnd.getAutoMarkdownBaseDir().empty() && flywithlua::FWLLua != nullptr) {
            lua_State* L = flywithlua::FWLLua;
            std::string resolved_dir;
            builder.push(L);
            lua_Debug ar = {};
            if (lua_getinfo(L, ">S", &ar) != 0 && ar.source != nullptr && ar.source[0] == '@') {
                std::string src(ar.source + 1);
                size_t sep = src.find_last_of("/\\");
                if (sep != std::string::npos) {
                    resolved_dir = src.substr(0, sep + 1);
                }
            }
            if (resolved_dir.empty()) {
                lua_getglobal(L, "SCRIPT_DIRECTORY");
                if (lua_isstring(L, -1)) {
                    resolved_dir = lua_tostring(L, -1);
                }
                lua_pop(L, 1);
            }
            if (!resolved_dir.empty()) {
                iwnd.setAutoMarkdownBaseDir(resolved_dir);
            }
        }

        const char* auto_base_dir = iwnd.getAutoMarkdownBaseDir().empty() ? nullptr : iwnd.getAutoMarkdownBaseDir().c_str();
        const char* explicit_base_dir = iwnd.hasExplicitMarkdownBaseDir()
            ? (iwnd.getExplicitMarkdownBaseDir().empty() ? "" : iwnd.getExplicitMarkdownBaseDir().c_str())
            : nullptr;
        flywithlua::ScopedMarkdownWindowBaseDir mdBaseDirScope(auto_base_dir, explicit_base_dir);

        int left, top, right, bottom;
        XPLMGetWindowGeometry(iwnd.getXWindow(), &left, &top, &right, &bottom);

        flywithlua::CopyDataRefsToLua();

        // Push an isolated Lua body ID scope so legacy scripts passing "" as a widget
        // label (e.g. Fmod_Demo.lua's imgui.SliderFloat("", ...)) never collide with
        // window->ID or trigger ImGui v1.92+'s empty-root-ID IM_ASSERT.
        ImGui::PushID("##fwl_lua_body");
        // Attempt to execute passed function and stop Lua if it fails for any reason.
        auto result = builder(sol::light<FloatingWindow>(iwnd), left, bottom);
        ImGui::PopID();
        if (!result.valid()) {
            sol::error err = result;
            flywithlua::panic(err.what());
        }
        flywithlua::CopyDataRefsToXPlane();
    });

    wnd->setErrorHandler([] (const std::string &errorMsg) {
        flywithlua::logMsg(logToDevCon, "FlyWithLua imgui error: " + errorMsg);
        lua_pushstring(flywithlua::FWLLua, errorMsg.c_str());
        // Need to find a way for this to work when we are using sol.
        // FindAndQuarantine (L);
        flywithlua::LuaIsRunning = false;
    });
}

/**
 * Accepts a function reference and creates an appropriate callback provider for actual callback setter.
 *
 * This function acts as a glue between Lua (sol2) and C++ implementation of callback setter. It allows to abstract away
 * whether the callback was passed by reference or by name when used together with LuaSetCallbackByName.
 *
 * @tparam setter Function which actually implements corresponding callback logic.
 * @param fwnd Pointer to FloatingWindow instance received from Lua as a light userdata.
 * @param callback Reference to the Lua callback function.
 */
template<CallbackSetter setter>
void LuaSetCallbackByRef(::sol::light<FloatingWindow> fwnd, ::sol::protected_function const& callback) {
    if (!callback) {
        flywithlua::panic("FlyWithLua Error: invalid or nil window builder passed to float_wnd_set_imgui_builder");
        // Need to find a way for this to work when we are using sol..
        // FindAndQuarantine (L);
        return;
    }
    setter(fwnd, [callback]() -> auto { return callback; });
}

/**
 * Accepts a function name and creates an appropriate callback provider for actual callback setter.
 *
 * Function with the specified name must exist in the global scope at the time when the callback is invoked. It is
 * responsibility of setter to ensure function validity before calling it.
 *
 * This function acts as a glue between Lua (sol2) and C++ implementation of callback setter. It allows to abstract away
 * whether the callback was passed by reference or by name when used together with LuaSetCallbackByName.
 *
 * @tparam setter Function which actually implements corresponding callback logic.
 * @param fwnd Pointer to FloatingWindow instance received from Lua as a light userdata.
 * @param callback_name Callback function name in the global scope.
 */
template<CallbackSetter setter>
void LuaSetCallbackByName(sol::light<FloatingWindow> fwnd, std::string const& callback_name) {
    setter(fwnd, [callback_name]() {
        sol::state_view lua(flywithlua::FWLLua);
        return lua[callback_name];
    });
}

void initFloatingWindowSupport() {
    // destroy old windows
    deinitFloatingWindowSupport();

    lua_State *L = flywithlua::FWLLua;

    lState = L;
    LoadImguiBindings();

    lua_register(L, "float_wnd_create", LuaCreateFloatingWindow);
    lua_register(L, "create_floating_window", LuaCreateFloatingWindow);
    lua_register(L, "float_wnd_set_title", LuaSetFloatingWindowTitle);
    lua_register(L, "imgui_push_font", LuaImguiPushFont);
    lua_register(L, "imgui_pop_font", LuaImguiPopFont);
    lua_register(L, "float_wnd_set_position", LuaSetFloatingWindowPosition);
    lua_register(L, "float_wnd_get_xplm_handle", LuaGetXPLMWindowHandle);
    lua_register(L, "float_wnd_get_dimensions", LuaGetFloatingWindowDimensions);
    lua_register(L, "float_wnd_load_image", LuaLoadFloatinWindowImage);
    lua_register(L, "float_wnd_delete_image", LuaDeleteFloatingWindowImage);
    lua_register(L, "float_wnd_destroy", LuaDestroyFloatingWindow);
    lua_register(L, "float_wnd_get_visible", LuaFloatingWindowGetVisible);
    lua_register(L, "float_wnd_set_visible", LuaFloatingWindowSetVisible);
    lua_register(L, "float_wnd_is_popped", LuaFloatingWindowIsPopped);
    lua_register(L, "float_wnd_is_front", LuaFloatingWindowIsFront);
    lua_register(L, "float_wnd_bring_to_front", LuaFloatingWindowBringToFront);
    lua_register(L, "float_wnd_is_vr", LuaFloatingWindowIsVR);
    lua_register(L, "float_wnd_set_resizing_limits", LuaSetFloatingWindowResizingLimits);
    lua_register(L, "float_wnd_set_positioning_mode", LuaSetFloatingWindowPositioningMode);
    lua_register(L, "float_wnd_set_gravity", LuaSetFloatingWindowGravity);
    lua_register(L, "float_wnd_set_geometry", LuaSetFloatingWindowGeometry);
    lua_register(L, "float_wnd_get_geometry", LuaGetFloatingWindowGeometry);
    lua_register(L, "float_wnd_set_imgui_cursor_handling", LuaFloatingWindowSetImguiCursorHandling);
    lua_register(L, "float_wnd_set_use_imgui_cursors", LuaFloatingWindowSetImguiCursorHandling);
    lua_register(L, "float_wnd_get_imgui_cursor_handling", LuaFloatingWindowGetImguiCursorHandling);
    lua_register(L, "float_wnd_get_use_imgui_cursors", LuaFloatingWindowGetImguiCursorHandling);
    lua_register(L, "float_wnd_set_scrolling", LuaFloatingWindowSetScrolling);
    lua_register(L, "float_wnd_set_scroll_handling", LuaFloatingWindowSetScrolling);
    lua_register(L, "float_wnd_set_drag_area", LuaFloatingWindowSetDragArea);
    lua_register(L, "float_wnd_clear_drag_area", LuaFloatingWindowClearDragArea);
    lua_register(L, "float_wnd_is_moving", LuaFloatingWindowIsMoving);
    lua_register(L, "float_wnd_set_glass", LuaFloatingWindowSetGlass);
    lua_register(L, "float_wnd_begin_chrome_body", LuaFloatingWindowBeginChromeBody);
    lua_register(L, "float_wnd_end_chrome_body", LuaFloatingWindowEndChromeBody);

    // Register modern font functions inside the imgui table namespace
    lua_getglobal(L, "imgui");
    if (lua_istable(L, -1)) {
        lua_pushcfunction(L, LuaImguiPushFont);
        lua_setfield(L, -2, "PushFont");
        lua_pushcfunction(L, LuaImguiPushFont);
        lua_setfield(L, -2, "push_font");
        lua_pushcfunction(L, LuaImguiPopFont);
        lua_setfield(L, -2, "PopFont");
        lua_pushcfunction(L, LuaImguiPopFont);
        lua_setfield(L, -2, "pop_font");
        lua_pushcfunction(L, LuaImguiGetFontList);
        lua_setfield(L, -2, "GetFontList");
        lua_pushcfunction(L, LuaImguiGetFontList);
        lua_setfield(L, -2, "get_font_list");
    }
    lua_pop(L, 1);

    // Register modern ImGee / LuiGee extensions (Markdown, TimedTooltip, and Widgets)
    flywithlua::InitImGeeSupport(L);

    // Register opinionated LuiGee managed window API (create_luigee_window / luigee_wnd_create / imgui.CreateWindow)
    RegisterLuiGeeWindowAPI(L);

#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
    // Instantiate FlyWithLua's passive 2D FlightOverlay host for modernized bubble() /
    // big_bubble() / huge_bubble() overlays (0 draw calls when empty; VR-safe).
    if (ImgWindow::sFontAtlas) {
        ImGuiContext* prevCtx = ImGui::GetCurrentContext();
        sOverlayWindow = std::make_unique<ImgOverlayWindow>("FlyWithLua Overlay");
        if (sOverlayWindow) {
            sOverlayWindow->WithOverlayContext([]() {
                ImGui::ApplyWindowChromeTheme(ImGui::WindowChromeTheme_Charcoal);
            });
            sOverlayWindow->SetVisible(true);
        }
        ImGui::SetCurrentContext(prevCtx);
    }
    lua_register(L, "_fwl_overlay_bubble", LuaOverlayBubble);
#endif

	::sol::state_view lua(L);
    lua.set_function("float_wnd_set_imgui_builder", sol::overload(LuaSetCallbackByName<LuaSetImguiBuilder>,
                                                                  LuaSetCallbackByRef<LuaSetImguiBuilder>));
    lua.set_function("float_wnd_set_ondraw", sol::overload(LuaSetCallbackByName<LuaSetOnDrawCallback>,
                                                           LuaSetCallbackByRef<LuaSetOnDrawCallback>));
    lua.set_function("float_wnd_set_onclick", sol::overload(LuaSetCallbackByName<LuaSetOnClickCallback>,
                                                            LuaSetCallbackByRef<LuaSetOnClickCallback>));
    lua.set_function("float_wnd_set_onclose", sol::overload(LuaSetCallbackByName<LuaSetOnCloseCallback>,
                                                            LuaSetCallbackByRef<LuaSetOnCloseCallback>));

    lua_pushnumber(L, 1);
    lua_setglobal(L, "SUPPORTS_FLOATING_WINDOWS");
}

void deinitFloatingWindowSupport() {
#if defined(IMGWINDOW_CONTRIB_IMGOVERLAYWINDOW_H) && defined(IMGUI_OVERLAY_CANVAS_H)
    sInDoEveryDraw = false;
    if (sOverlayWindow) {
        sOverlayWindow->ClearAll();
        sOverlayWindow.reset();
    }
#endif
    DeinitLuiGeeWindows(flywithlua::FWLLua);
    floatingWindows.clear();
    for (auto texId : textureIDs) {
        ImgWindow::DeleteTexture(texId);
    }
    textureIDs.clear();
}

bool FindAndQuarantine (lua_State *L)
{
  if (flywithlua::developer_mode == 1)
  {
    return false;
  }

  int result = 0;
  int wait = 0;
  lua_Debug debug;
  // 1 here means the function which called the current function.
  if (!lua_getstack(L, 1, &debug)) { /* Oops, panic or something... */ }
  if (!lua_getinfo(L, "S", &debug)) { /* Oops, panic again! */ }

  std::ostringstream oss_function_script_path, oss_script_name, oss_script_path_name, oss_quarantine_path_name;
  oss_function_script_path << "FlyWithLua Info: Function Script Path From Stack " << debug.short_src;
  std::string ScriptName = debug.short_src;
  const size_t last_slash_idx = ScriptName.find_last_of("/");
  if (std::string::npos != last_slash_idx)
  {
    ScriptName.erase(0, last_slash_idx + 1);
  }

  oss_script_name << "FlyWithLua Info: Function Script Name From Stack " << ScriptName;

  oss_script_path_name << flywithlua::scriptDir << "/" << ScriptName;
  std::string script_path_name = oss_script_path_name.str();

  oss_quarantine_path_name << flywithlua::quarantineDir << ScriptName;
  std::string quarantine_path_name = oss_quarantine_path_name.str();

  result = rename(script_path_name.c_str(), quarantine_path_name.c_str());
  if (result == 0)
  {
    flywithlua::logMsg(logToDevCon,
                         ("FlyWithLua Info: 3rd Moved Bad Script to " + quarantine_path_name));
  }
  else
  {
    flywithlua::logMsg(logToDevCon,
                         ("FlyWithLua Info: Could not move bad script to " + quarantine_path_name));
  }

  flywithlua::LuaIsRunning = false;
  flywithlua::found_bad_function_script = 1;
  throw std::logic_error(ScriptName.c_str());
  flywithlua::DebugLua();
}

void processPendingWindowActions() {
    for (const auto& wnd : floatingWindows) {
        if (auto fwlWnd = std::dynamic_pointer_cast<FlyWithLuaWindow>(wnd)) {
            fwlWnd->processPendingPositionMode();
        }
    }
}

void onFlightLoop() {
#if defined(IMGUI_DOC_VIEWER_H)
    BuiltInGuideSlot* pendingSlots[] = {
        &s_ReferenceManualSlot, &s_LuiGeeGuideSlot, &s_ModernXplmGuideSlot,
        &s_FontGuideSlot, &s_SubfoldersGuideSlot
    };
    for (BuiltInGuideSlot* slot : pendingSlots) {
        if (slot->pendingAction != PendingBuiltInGuideAction::None) {
            PendingBuiltInGuideAction action = slot->pendingAction;
            slot->pendingAction = PendingBuiltInGuideAction::None;
            ExecuteBuiltInGuideAction(*slot, action);
        }
    }
#endif
    for (auto it = floatingWindows.begin(); it != floatingWindows.end(); ) {
        auto wnd = *it;
        auto fwlWnd = std::dynamic_pointer_cast<FlyWithLuaWindow>(wnd);
        const bool destroyIfHidden = fwlWnd ? fwlWnd->shouldDestroyWhenHidden() : !wnd->getIsCmdVisible();
        if (destroyIfHidden && !wnd->isVisible()) {
            if (fwlWnd) {
                fwlWnd->flushPrefs();
            }
            wnd->reportClose();
            it = floatingWindows.erase(it);
        } else {
            if (fwlWnd) {
                fwlWnd->onFlightLoopTick();
            }
            if (wnd->isVisible()) {
                wnd->moveFromOrToVR();
            }
            ++it;
        }
    }
#if defined(IMGUI_DOC_VIEWER_H)
    BuiltInGuideSlot* vrSlots[] = {
        &s_ReferenceManualSlot, &s_LuiGeeGuideSlot, &s_ModernXplmGuideSlot,
        &s_FontGuideSlot, &s_SubfoldersGuideSlot
    };
    for (BuiltInGuideSlot* slot : vrSlots) {
        if (slot->window && slot->window->isVisible()) {
            slot->window->moveFromOrToVR();
        }
    }
    SyncBuiltInDocMenuCheckmarks();
#endif
}

} // namespace flwnd
