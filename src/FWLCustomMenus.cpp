#include "FWLCustomMenus.h"
#include "FlyWithLua.h"

#include "XPLMMenus.h"
#include "XPLMUtilities.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace flywithlua {
namespace {

struct ManagedMenuItem {
    int        index     = -1;
    uintptr_t  itemToken = 0;
    int        itemRef   = LUA_NOREF;
    bool       isSeparator = false;
};

struct ManagedMenu {
    XPLMMenuID                   id            = nullptr;
    XPLMMenuID                   parentId      = nullptr;
    int                          parentItemIdx = -1;
    uintptr_t                    menuToken     = 0;
    int                          handlerRef    = LUA_NOREF;
    std::string                  handlerName;
    int                          menuRef       = LUA_NOREF;
    std::vector<ManagedMenuItem> items;
};

struct RootTrackedItem {
    int       index     = -1;
    uintptr_t itemToken = 0;
    int       itemRef   = LUA_NOREF;
};

int                                             sProtectedPluginsItem = 0;
uintptr_t                                       sNextToken            = 1;
std::unordered_map<XPLMMenuID, ManagedMenu>     sMenusById;
std::unordered_map<uintptr_t, XPLMMenuID>       sMenuIdByToken;
std::unordered_map<uintptr_t, int>              sItemRefByToken;
std::vector<XPLMMenuID>                         sCreationOrder;
std::vector<RootTrackedItem>                    sPluginsRootItems;
std::vector<RootTrackedItem>                    sAircraftRootItems;

XPLMMenuID GetPluginsMenuSafe() {
    return XPLMFindPluginsMenu();
}

XPLMMenuID GetAircraftMenuSafe() {
#if defined(XPLM300)
    return XPLMFindAircraftMenu();
#else
    return nullptr;
#endif
}

bool IsPluginsMenu(XPLMMenuID id) {
    XPLMMenuID p = GetPluginsMenuSafe();
    return (p != nullptr && id == p);
}

bool IsAircraftMenu(XPLMMenuID id) {
    XPLMMenuID a = GetAircraftMenuSafe();
    return (a != nullptr && id == a);
}

bool IsManagedMenu(XPLMMenuID id) {
    return (id != nullptr && sMenusById.find(id) != sMenusById.end());
}

bool IsRootIndexOwned(const std::vector<RootTrackedItem>& rootItems, int idx) {
    for (const auto& it : rootItems) {
        if (it.index == idx) return true;
    }
    return false;
}

void UnrefLuaRef(lua_State* L, int& ref) {
    if (L != nullptr && ref != LUA_NOREF && ref != LUA_REFNIL) {
        luaL_unref(L, LUA_REGISTRYINDEX, ref);
    }
    ref = LUA_NOREF;
}

void EraseItemToken(lua_State* L, uintptr_t token) {
    if (token == 0) return;
    auto it = sItemRefByToken.find(token);
    if (it != sItemRefByToken.end()) {
        int ref = it->second;
        UnrefLuaRef(L, ref);
        sItemRefByToken.erase(it);
    }
}

void DestroyMenuRecursive(lua_State* L, XPLMMenuID menuId) {
    auto it = sMenusById.find(menuId);
    if (it == sMenusById.end()) return;

    // Collect and destroy any direct child submenus first (leaf-before-parent)
    std::vector<XPLMMenuID> children;
    for (const auto& kv : sMenusById) {
        if (kv.second.parentId == menuId && kv.first != menuId) {
            children.push_back(kv.first);
        }
    }
    for (XPLMMenuID child : children) {
        DestroyMenuRecursive(L, child);
    }

    it = sMenusById.find(menuId);
    if (it == sMenusById.end()) return;

    ManagedMenu& m = it->second;
    for (auto& item : m.items) {
        EraseItemToken(L, item.itemToken);
        item.itemRef = LUA_NOREF;
    }
    m.items.clear();

    UnrefLuaRef(L, m.handlerRef);
    UnrefLuaRef(L, m.menuRef);
    sMenuIdByToken.erase(m.menuToken);

    XPLMDestroyMenu(menuId);

    sMenusById.erase(it);
    sCreationOrder.erase(
        std::remove(sCreationOrder.begin(), sCreationOrder.end(), menuId),
        sCreationOrder.end());
}

void FWLCustomMenuHandler(void* inMenuRef, void* inItemRef) {
    if (!LuaIsRunning || FWLLua == nullptr) return;

    const uintptr_t menuToken = reinterpret_cast<uintptr_t>(inMenuRef);
    const uintptr_t itemToken = reinterpret_cast<uintptr_t>(inItemRef);

    auto idIt = sMenuIdByToken.find(menuToken);
    if (idIt == sMenuIdByToken.end()) return;

    auto menuIt = sMenusById.find(idIt->second);
    if (menuIt == sMenusById.end()) return;

    // Copy dispatch fields before invoking Lua in case the handler mutates/destroys menus
    const int         handlerRef  = menuIt->second.handlerRef;
    const std::string handlerName = menuIt->second.handlerName;
    const int         menuRef     = menuIt->second.menuRef;

    int itemRef = LUA_NOREF;
    if (itemToken != 0) {
        auto itemIt = sItemRefByToken.find(itemToken);
        if (itemIt != sItemRefByToken.end()) {
            itemRef = itemIt->second;
        }
    }

    lua_State* L = FWLLua;
    CopyDataRefsToLua();

    bool pushedFn = false;
    if (handlerRef != LUA_NOREF && handlerRef != LUA_REFNIL) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, handlerRef);
        if (lua_isfunction(L, -1)) {
            pushedFn = true;
        } else {
            lua_pop(L, 1);
        }
    } else if (!handlerName.empty()) {
        lua_getglobal(L, handlerName.c_str());
        if (lua_isfunction(L, -1)) {
            pushedFn = true;
        } else {
            lua_pop(L, 1);
            // Fall back to evaluating handlerName as a Lua snippet (matching add_macro ergonomics)
            if (luaL_dostring(L, handlerName.c_str()) != 0) {
                const char* err = lua_tostring(L, -1);
                logMsg(logToDevCon, std::string("FlyWithLua Error (XPLMMenu handler): ") + (err ? err : "unknown error"));
                lua_pop(L, 1);
                LuaIsRunning = false;
            }
            CopyDataRefsToXPlane();
            return;
        }
    }

    if (!pushedFn) {
        CopyDataRefsToXPlane();
        return;
    }

    // Arg 1: menu_ref
    if (menuRef != LUA_NOREF && menuRef != LUA_REFNIL) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, menuRef);
    } else {
        lua_pushnil(L);
    }

    // Arg 2: item_ref
    if (itemRef != LUA_NOREF && itemRef != LUA_REFNIL) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, itemRef);
    } else {
        lua_pushnil(L);
    }

    if (lua_pcall(L, 2, 0, 0) != 0) {
        const char* err = lua_tostring(L, -1);
        logMsg(logToDevCon, std::string("FlyWithLua Error (XPLMMenu handler): ") + (err ? err : "unknown error"));
        lua_pop(L, 1);
        LuaIsRunning = false;
    }

    CopyDataRefsToXPlane();
}

XPLMMenuID ExtractMenuArg(lua_State* L, int idx, const char* fnName, bool allowNil = false) {
    if (lua_isnoneornil(L, idx)) {
        if (allowNil) return nullptr;
        logMsg(logToDevCon, std::string("FlyWithLua Error: Nil menu handle passed to ") + fnName + ".");
        LuaIsRunning = false;
        return nullptr;
    }
    if (!lua_islightuserdata(L, idx)) {
        logMsg(logToDevCon, std::string("FlyWithLua Error: Invalid menu handle passed to ") + fnName + ".");
        LuaIsRunning = false;
        return nullptr;
    }
    XPLMMenuID id = static_cast<XPLMMenuID>(lua_touserdata(L, idx));
    if (id == nullptr) {
        if (allowNil) return nullptr;
        logMsg(logToDevCon, std::string("FlyWithLua Error: Null menu handle passed to ") + fnName + ".");
        LuaIsRunning = false;
        return nullptr;
    }
    if (!IsPluginsMenu(id) && !IsAircraftMenu(id) && !IsManagedMenu(id)) {
        logMsg(logToDevCon, std::string("FlyWithLua Error: Unmanaged or destroyed menu handle passed to ") + fnName + ".");
        LuaIsRunning = false;
        return nullptr;
    }
    return id;
}

bool ValidateRootIndexAccess(XPLMMenuID menuId, int itemIdx, const char* fnName) {
    if (IsPluginsMenu(menuId)) {
        if (itemIdx == sProtectedPluginsItem || !IsRootIndexOwned(sPluginsRootItems, itemIdx)) {
            logMsg(logToDevCon, std::string("FlyWithLua Error: ") + fnName +
                                " cannot modify FlyWithLua's built-in or unowned Plugins menu item.");
            return false;
        }
    } else if (IsAircraftMenu(menuId)) {
        if (!IsRootIndexOwned(sAircraftRootItems, itemIdx)) {
            logMsg(logToDevCon, std::string("FlyWithLua Error: ") + fnName +
                                " cannot modify unowned Aircraft menu item.");
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Lua C Bindings
// ---------------------------------------------------------------------------

int LuaXPLMFindPluginsMenu(lua_State* L) {
    XPLMMenuID id = GetPluginsMenuSafe();
    if (id != nullptr) {
        lua_pushlightuserdata(L, id);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

int LuaXPLMFindAircraftMenu(lua_State* L) {
    XPLMMenuID id = GetAircraftMenuSafe();
    if (id != nullptr) {
        lua_pushlightuserdata(L, id);
    } else {
        lua_pushnil(L);
    }
    return 1;
}

// XPLMCreateMenu(name [, parent_menu [, parent_item_idx [, handler [, menu_ref]]]]) -> menu_id | nil
int LuaXPLMCreateMenu(lua_State* L) {
    if (!lua_isstring(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMCreateMenu requires a non-empty menu name string.");
        LuaIsRunning = false;
        return 0;
    }
    const char* name = lua_tostring(L, 1);
    if (!name || name[0] == '\0') {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMCreateMenu requires a non-empty menu name string.");
        LuaIsRunning = false;
        return 0;
    }

    const int top = lua_gettop(L);
    XPLMMenuID parentId = nullptr;
    if (top >= 2 && !lua_isnil(L, 2)) {
        parentId = ExtractMenuArg(L, 2, "XPLMCreateMenu", true);
        if (parentId == nullptr) return 0; // ExtractMenuArg already logged error
    }

    int parentItemIdx = 0;
    if (parentId != nullptr) {
        if (top < 3 || !lua_isnumber(L, 3)) {
            logMsg(logToDevCon, "FlyWithLua Error: XPLMCreateMenu requires a numeric parent_item_idx when parent_menu is specified.");
            LuaIsRunning = false;
            return 0;
        }
        parentItemIdx = static_cast<int>(lua_tointeger(L, 3));
        if (parentItemIdx < 0) {
            logMsg(logToDevCon, "FlyWithLua Error: Negative parent_item_idx passed to XPLMCreateMenu.");
            LuaIsRunning = false;
            return 0;
        }
        if (!ValidateRootIndexAccess(parentId, parentItemIdx, "XPLMCreateMenu")) {
            lua_pushnil(L);
            return 1;
        }
    }

    int handlerRef = LUA_NOREF;
    std::string handlerName;
    bool hasHandler = false;
    if (top >= 4 && !lua_isnil(L, 4)) {
        if (lua_isfunction(L, 4)) {
            lua_pushvalue(L, 4);
            handlerRef = luaL_ref(L, LUA_REGISTRYINDEX);
            hasHandler = true;
        } else if (lua_type(L, 4) == LUA_TSTRING) {
            handlerName = lua_tostring(L, 4);
            hasHandler  = !handlerName.empty();
        } else {
            logMsg(logToDevCon, "FlyWithLua Error: XPLMCreateMenu handler must be a function, string, or nil.");
            LuaIsRunning = false;
            return 0;
        }
    }

    int menuRef = LUA_NOREF;
    if (top >= 5 && !lua_isnil(L, 5)) {
        lua_pushvalue(L, 5);
        menuRef = luaL_ref(L, LUA_REGISTRYINDEX);
    }

    const uintptr_t menuToken = sNextToken++;
    XPLMMenuID newMenu = XPLMCreateMenu(
        name,
        parentId,
        parentItemIdx,
        hasHandler ? FWLCustomMenuHandler : nullptr,
        reinterpret_cast<void*>(menuToken));

    if (newMenu == nullptr) {
        UnrefLuaRef(L, handlerRef);
        UnrefLuaRef(L, menuRef);
        lua_pushnil(L);
        return 1;
    }

    ManagedMenu entry;
    entry.id            = newMenu;
    entry.parentId      = parentId;
    entry.parentItemIdx = parentItemIdx;
    entry.menuToken     = menuToken;
    entry.handlerRef    = handlerRef;
    entry.handlerName   = std::move(handlerName);
    entry.menuRef       = menuRef;

    sMenusById[newMenu]       = std::move(entry);
    sMenuIdByToken[menuToken] = newMenu;
    sCreationOrder.push_back(newMenu);

    lua_pushlightuserdata(L, newMenu);
    return 1;
}

int LuaXPLMDestroyMenu(lua_State* L) {
    if (lua_isnoneornil(L, 1)) return 0;
    if (!lua_islightuserdata(L, 1)) {
        logMsg(logToDevCon, "FlyWithLua Error: Invalid menu handle passed to XPLMDestroyMenu.");
        LuaIsRunning = false;
        return 0;
    }
    XPLMMenuID id = static_cast<XPLMMenuID>(lua_touserdata(L, 1));
    if (id == nullptr) return 0;
    if (IsPluginsMenu(id) || IsAircraftMenu(id)) {
        logMsg(logToDevCon, "FlyWithLua Error: Cannot destroy X-Plane's Plugins or Aircraft root menu.");
        return 0;
    }
    // Safe no-op if already destroyed
    DestroyMenuRecursive(L, id);
    return 0;
}

int LuaXPLMClearAllMenuItems(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMClearAllMenuItems");
    if (id == nullptr) return 0;

    if (IsPluginsMenu(id) || IsAircraftMenu(id)) {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMClearAllMenuItems is not permitted on X-Plane's Plugins or Aircraft root menu.");
        return 0;
    }

    // Destroy any child submenus attached to this menu before clearing its items
    std::vector<XPLMMenuID> children;
    for (const auto& kv : sMenusById) {
        if (kv.second.parentId == id && kv.first != id) {
            children.push_back(kv.first);
        }
    }
    for (XPLMMenuID child : children) {
        DestroyMenuRecursive(L, child);
    }

    auto it = sMenusById.find(id);
    if (it != sMenusById.end()) {
        for (auto& item : it->second.items) {
            EraseItemToken(L, item.itemToken);
            item.itemRef = LUA_NOREF;
        }
        it->second.items.clear();
        XPLMClearAllMenuItems(id);
    }
    return 0;
}

// XPLMAppendMenuItem(menu, item_name [, item_ref [, ignored]]) -> idx
int LuaXPLMAppendMenuItem(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMAppendMenuItem");
    if (id == nullptr) return 0;

    if (!lua_isstring(L, 2)) {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMAppendMenuItem requires a string item name.");
        LuaIsRunning = false;
        return 0;
    }
    const char* itemName = lua_tostring(L, 2);
    if (!itemName) itemName = "";

    uintptr_t itemToken = 0;
    int itemRef = LUA_NOREF;
    if (lua_gettop(L) >= 3 && !lua_isnil(L, 3)) {
        lua_pushvalue(L, 3);
        itemRef   = luaL_ref(L, LUA_REGISTRYINDEX);
        itemToken = sNextToken++;
    }

    const int idx = XPLMAppendMenuItem(id, itemName, reinterpret_cast<void*>(itemToken), 0);
    if (idx < 0) {
        UnrefLuaRef(L, itemRef);
        lua_pushinteger(L, idx);
        return 1;
    }

    if (itemToken != 0) {
        sItemRefByToken[itemToken] = itemRef;
    }

    if (IsPluginsMenu(id)) {
        sPluginsRootItems.push_back(RootTrackedItem{idx, itemToken, itemRef});
    } else if (IsAircraftMenu(id)) {
        sAircraftRootItems.push_back(RootTrackedItem{idx, itemToken, itemRef});
    } else {
        auto it = sMenusById.find(id);
        if (it != sMenusById.end()) {
            it->second.items.push_back(ManagedMenuItem{idx, itemToken, itemRef, false});
        }
    }

    lua_pushinteger(L, idx);
    return 1;
}

// XPLMAppendMenuItemWithCommand(menu, item_name, command_ref_or_name) -> idx
int LuaXPLMAppendMenuItemWithCommand(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMAppendMenuItemWithCommand");
    if (id == nullptr) return 0;

    if (!lua_isstring(L, 2)) {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMAppendMenuItemWithCommand requires a string item name.");
        LuaIsRunning = false;
        return 0;
    }
    const char* itemName = lua_tostring(L, 2);
    if (!itemName) itemName = "";

    XPLMCommandRef cmdRef = nullptr;
    if (lua_type(L, 3) == LUA_TSTRING) {
        const char* cmdName = lua_tostring(L, 3);
        if (cmdName && cmdName[0] != '\0') {
            cmdRef = XPLMFindCommand(cmdName);
        }
        if (cmdRef == nullptr) {
            logMsg(logToDevCon, std::string("FlyWithLua Warning: XPLMAppendMenuItemWithCommand could not find command \"") +
                                (cmdName ? cmdName : "") + "\".");
            lua_pushinteger(L, -1);
            return 1;
        }
    } else if (lua_islightuserdata(L, 3)) {
        cmdRef = static_cast<XPLMCommandRef>(lua_touserdata(L, 3));
        if (cmdRef == nullptr) {
            logMsg(logToDevCon, "FlyWithLua Error: Null command handle passed to XPLMAppendMenuItemWithCommand.");
            LuaIsRunning = false;
            return 0;
        }
    } else {
        logMsg(logToDevCon, "FlyWithLua Error: XPLMAppendMenuItemWithCommand requires a command name string or XPLMCommandRef handle.");
        LuaIsRunning = false;
        return 0;
    }

#if defined(XPLM300)
    const int idx = XPLMAppendMenuItemWithCommand(id, itemName, cmdRef);
#else
    (void)cmdRef;
    const int idx = -1;
#endif
    if (idx < 0) {
        lua_pushinteger(L, idx);
        return 1;
    }

    if (IsPluginsMenu(id)) {
        sPluginsRootItems.push_back(RootTrackedItem{idx, 0, LUA_NOREF});
    } else if (IsAircraftMenu(id)) {
        sAircraftRootItems.push_back(RootTrackedItem{idx, 0, LUA_NOREF});
    } else {
        auto it = sMenusById.find(id);
        if (it != sMenusById.end()) {
            it->second.items.push_back(ManagedMenuItem{idx, 0, LUA_NOREF, false});
        }
    }

    lua_pushinteger(L, idx);
    return 1;
}

int LuaXPLMAppendMenuSeparator(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMAppendMenuSeparator");
    if (id == nullptr) return 0;

    if (IsPluginsMenu(id) || IsAircraftMenu(id)) {
        logMsg(logToDevCon, "FlyWithLua Warning: XPLMAppendMenuSeparator is only supported on script-created menus.");
        return 0;
    }

    auto it = sMenusById.find(id);
    if (it != sMenusById.end()) {
        const int nextIdx = static_cast<int>(it->second.items.size());
        XPLMAppendMenuSeparator(id);
        it->second.items.push_back(ManagedMenuItem{nextIdx, 0, LUA_NOREF, true});
    }
    return 0;
}

int LuaXPLMSetMenuItemName(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMSetMenuItemName");
    if (id == nullptr) return 0;
    if (!lua_isnumber(L, 2) || !lua_isstring(L, 3)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to XPLMSetMenuItemName.");
        LuaIsRunning = false;
        return 0;
    }
    const int idx = static_cast<int>(lua_tointeger(L, 2));
    if (idx < 0 || !ValidateRootIndexAccess(id, idx, "XPLMSetMenuItemName")) return 0;
    XPLMSetMenuItemName(id, idx, lua_tostring(L, 3), 0);
    return 0;
}

int LuaXPLMCheckMenuItem(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMCheckMenuItem");
    if (id == nullptr) return 0;
    if (!lua_isnumber(L, 2)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to XPLMCheckMenuItem.");
        LuaIsRunning = false;
        return 0;
    }
    const int idx = static_cast<int>(lua_tointeger(L, 2));
    if (idx < 0 || !ValidateRootIndexAccess(id, idx, "XPLMCheckMenuItem")) return 0;

    XPLMMenuCheck checkState = xplm_Menu_NoCheck;
    if (lua_isboolean(L, 3)) {
        checkState = lua_toboolean(L, 3) ? xplm_Menu_Checked : xplm_Menu_Unchecked;
    } else if (lua_isnumber(L, 3)) {
        const int raw = static_cast<int>(lua_tointeger(L, 3));
        if (raw == xplm_Menu_Unchecked) checkState = xplm_Menu_Unchecked;
        else if (raw == xplm_Menu_Checked) checkState = xplm_Menu_Checked;
        else checkState = xplm_Menu_NoCheck;
    } else {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong check state argument to XPLMCheckMenuItem.");
        LuaIsRunning = false;
        return 0;
    }

    XPLMCheckMenuItem(id, idx, checkState);
    return 0;
}

int LuaXPLMCheckMenuItemState(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMCheckMenuItemState");
    if (id == nullptr) return 0;
    if (!lua_isnumber(L, 2)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to XPLMCheckMenuItemState.");
        LuaIsRunning = false;
        return 0;
    }
    const int idx = static_cast<int>(lua_tointeger(L, 2));
    if (idx < 0) {
        lua_pushinteger(L, xplm_Menu_NoCheck);
        return 1;
    }
    XPLMMenuCheck outCheck = xplm_Menu_NoCheck;
    XPLMCheckMenuItemState(id, idx, &outCheck);
    lua_pushinteger(L, static_cast<lua_Integer>(outCheck));
    return 1;
}

int LuaXPLMEnableMenuItem(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMEnableMenuItem");
    if (id == nullptr) return 0;
    if (!lua_isnumber(L, 2) || lua_isnoneornil(L, 3)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to XPLMEnableMenuItem.");
        LuaIsRunning = false;
        return 0;
    }
    const int idx = static_cast<int>(lua_tointeger(L, 2));
    if (idx < 0 || !ValidateRootIndexAccess(id, idx, "XPLMEnableMenuItem")) return 0;

    int enabled = 0;
    if (lua_isboolean(L, 3)) {
        enabled = lua_toboolean(L, 3) ? 1 : 0;
    } else if (lua_isnumber(L, 3)) {
        enabled = (lua_tointeger(L, 3) != 0) ? 1 : 0;
    }
    XPLMEnableMenuItem(id, idx, enabled);
    return 0;
}

int LuaXPLMRemoveMenuItem(lua_State* L) {
    XPLMMenuID id = ExtractMenuArg(L, 1, "XPLMRemoveMenuItem");
    if (id == nullptr) return 0;
    if (!lua_isnumber(L, 2)) {
        logMsg(logToDevCon, "FlyWithLua Error: Wrong arguments to XPLMRemoveMenuItem.");
        LuaIsRunning = false;
        return 0;
    }
    const int idx = static_cast<int>(lua_tointeger(L, 2));
    if (idx < 0 || !ValidateRootIndexAccess(id, idx, "XPLMRemoveMenuItem")) return 0;

    // Destroy any child submenu attached directly to this item index before removing it
    std::vector<XPLMMenuID> attachedChildren;
    for (const auto& kv : sMenusById) {
        if (kv.second.parentId == id && kv.second.parentItemIdx == idx) {
            attachedChildren.push_back(kv.first);
        }
    }
    for (XPLMMenuID child : attachedChildren) {
        DestroyMenuRecursive(L, child);
    }

    // Keep child parentItemIdx values synchronized with XPLM's index shift
    for (auto& kv : sMenusById) {
        if (kv.second.parentId == id && kv.second.parentItemIdx > idx) {
            kv.second.parentItemIdx--;
        }
    }

    auto removeFromRoot = [&](std::vector<RootTrackedItem>& rootVec) {
        for (auto it = rootVec.begin(); it != rootVec.end(); ) {
            if (it->index == idx) {
                EraseItemToken(L, it->itemToken);
                it = rootVec.erase(it);
            } else {
                if (it->index > idx) it->index--;
                ++it;
            }
        }
    };

    if (IsPluginsMenu(id)) {
        removeFromRoot(sPluginsRootItems);
    } else if (IsAircraftMenu(id)) {
        removeFromRoot(sAircraftRootItems);
    } else {
        auto mIt = sMenusById.find(id);
        if (mIt != sMenusById.end()) {
            auto& vec = mIt->second.items;
            for (auto it = vec.begin(); it != vec.end(); ) {
                if (it->index == idx) {
                    EraseItemToken(L, it->itemToken);
                    it = vec.erase(it);
                } else {
                    if (it->index > idx) it->index--;
                    ++it;
                }
            }
        }
    }

    XPLMRemoveMenuItem(id, idx);
    return 0;
}

} // namespace

void RegisterCustomMenuAPI(lua_State* L, int protectedPluginsMenuItemIdx) {
    sProtectedPluginsItem = protectedPluginsMenuItemIdx;

    lua_register(L, "XPLMFindPluginsMenu",           LuaXPLMFindPluginsMenu);
    lua_register(L, "XPLMFindAircraftMenu",          LuaXPLMFindAircraftMenu);
    lua_register(L, "XPLMCreateMenu",                LuaXPLMCreateMenu);
    lua_register(L, "XPLMDestroyMenu",               LuaXPLMDestroyMenu);
    lua_register(L, "XPLMClearAllMenuItems",         LuaXPLMClearAllMenuItems);
    lua_register(L, "XPLMAppendMenuItem",            LuaXPLMAppendMenuItem);
    lua_register(L, "XPLMAppendMenuItemWithCommand", LuaXPLMAppendMenuItemWithCommand);
    lua_register(L, "XPLMAppendMenuSeparator",       LuaXPLMAppendMenuSeparator);
    lua_register(L, "XPLMSetMenuItemName",           LuaXPLMSetMenuItemName);
    lua_register(L, "XPLMCheckMenuItem",             LuaXPLMCheckMenuItem);
    lua_register(L, "XPLMCheckMenuItemState",        LuaXPLMCheckMenuItemState);
    lua_register(L, "XPLMEnableMenuItem",            LuaXPLMEnableMenuItem);
    lua_register(L, "XPLMRemoveMenuItem",            LuaXPLMRemoveMenuItem);

    lua_pushinteger(L, xplm_Menu_NoCheck);   lua_setglobal(L, "xplm_Menu_NoCheck");
    lua_pushinteger(L, xplm_Menu_Unchecked); lua_setglobal(L, "xplm_Menu_Unchecked");
    lua_pushinteger(L, xplm_Menu_Checked);   lua_setglobal(L, "xplm_Menu_Checked");
}

void DeinitCustomMenus(lua_State* L) {
    // 1. Destroy all script-created submenus/menubar menus in strict reverse creation order
    //    (guarantees children are destroyed before parents, and unrefs all Lua refs cleanly)
    std::vector<XPLMMenuID> toDestroy = sCreationOrder;
    for (auto it = toDestroy.rbegin(); it != toDestroy.rend(); ++it) {
        DestroyMenuRecursive(L, *it);
    }

    // 2. Remove all script-appended root items on XPLMFindPluginsMenu() in descending index order
    //    so shifting indices never corrupt earlier items and FlyWithLua's index 0 stays untouched
    if (!sPluginsRootItems.empty()) {
        XPLMMenuID pluginsMenu = GetPluginsMenuSafe();
        std::sort(sPluginsRootItems.begin(), sPluginsRootItems.end(),
                  [](const RootTrackedItem& a, const RootTrackedItem& b) { return a.index > b.index; });
        for (auto& item : sPluginsRootItems) {
            EraseItemToken(L, item.itemToken);
            if (pluginsMenu != nullptr && item.index >= 0 && item.index != sProtectedPluginsItem) {
                XPLMRemoveMenuItem(pluginsMenu, item.index);
            }
        }
        sPluginsRootItems.clear();
    }

    // 3. Remove any script-appended root items on XPLMFindAircraftMenu() in descending index order
    if (!sAircraftRootItems.empty()) {
        XPLMMenuID aircraftMenu = GetAircraftMenuSafe();
        std::sort(sAircraftRootItems.begin(), sAircraftRootItems.end(),
                  [](const RootTrackedItem& a, const RootTrackedItem& b) { return a.index > b.index; });
        for (auto& item : sAircraftRootItems) {
            EraseItemToken(L, item.itemToken);
            if (aircraftMenu != nullptr && item.index >= 0) {
                XPLMRemoveMenuItem(aircraftMenu, item.index);
            }
        }
        sAircraftRootItems.clear();
    }

    // 4. Release any remaining orphaned item refs defensively
    for (auto& kv : sItemRefByToken) {
        int ref = kv.second;
        UnrefLuaRef(L, ref);
    }
    sItemRefByToken.clear();
    sMenuIdByToken.clear();
    sMenusById.clear();
    sCreationOrder.clear();
}

} // namespace flywithlua
