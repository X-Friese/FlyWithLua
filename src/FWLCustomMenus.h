#ifndef FWL_CUSTOM_MENUS_H_
#define FWL_CUSTOM_MENUS_H_

#include <lua.hpp>

namespace flywithlua {

// Registers reload-safe XPLMMenus wrappers (XPLMFindPluginsMenu, XPLMFindAircraftMenu,
// XPLMCreateMenu, XPLMDestroyMenu, XPLMClearAllMenuItems, XPLMAppendMenuItem,
// XPLMAppendMenuItemWithCommand, XPLMAppendMenuSeparator, XPLMSetMenuItemName,
// XPLMCheckMenuItem, XPLMCheckMenuItemState, XPLMEnableMenuItem, XPLMRemoveMenuItem)
// and XPLMMenuCheck constants (xplm_Menu_NoCheck, xplm_Menu_Unchecked, xplm_Menu_Checked).
void RegisterCustomMenuAPI(lua_State* L, int protectedPluginsMenuItemIdx);

// Destroys all script-created menus in strict leaf-first order, removes all script-added
// root items from Plugins/Aircraft menus in descending index order (protecting FlyWithLua's
// own menu entry), and releases all LUA_REGISTRYINDEX callback/item references cleanly.
// Must be called BEFORE lua_close(L) on script reload and plugin disable.
void DeinitCustomMenus(lua_State* L);

} // namespace flywithlua

#endif // FWL_CUSTOM_MENUS_H_
