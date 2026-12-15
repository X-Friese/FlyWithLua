#ifndef _FLYWITHLUA_H_
#define _FLYWITHLUA_H_

// (Open)GL
#include "SystemGL.h"

#include <string>
#include <vector>
#include <lua.hpp>

// Fmod insperation from Camille Bachmann
// https://bitbucket.org/Squirrel_FS/fmodplugin/src/master/

// include Fmod
#include "fmod.h"
#include "fmod_studio.h"
#include "fmod_errors.h"
#include "FmodIntegration.h"

#include "XPLMSound.h"
#include "XPLMMenus.h"
#include "XPLMUtilities.h"

//Teddii: Enum fuer "logMsg"
enum ELogType
{
    logToAll    = 0,
    logToDevCon = 1
};

namespace flywithlua {

void logMsg (ELogType logType, std::string message ); //Teddii: added parameter logType //void logMsg ( std::string message );
void CopyDataRefsToLua( void );
void CopyDataRefsToXPlane( void );

/**
 * Log the error message and stop FlyWithLua.
 *
 * This is a very rudimentary error handling function at this time, as it doesn't do anything to interrupt Lua execution
 * if it is called from within Lua code. Hopefully this will improve in future. It is recommended to use this function
 * instead of simply setting LuaIsRunning to false because it would make transition to the new error handling simpler.
 *
 * @param message Message to report.
 */
void panic(const std::string& message);

extern bool LuaIsRunning;                       // Are we working with Lua?
extern bool WeAreNotInDrawingState;
extern lua_State   *FWLLua;

extern std::string systemDir;
extern std::string pluginMainDir;
extern std::string scriptDir;
extern std::string quarantineDir;
const char* GetPluginVersionNo();
extern bool ReadAllScriptFiles();
extern int found_bad_function_script;
extern void DebugLua();
extern void process_read_ini_file();
extern int developer_mode;
extern int dev_console_auto_open_on_error;
extern int max_macros_per_menu;
extern int verbose_logging_mode;
extern int imgui_debug_popup;
extern int imgui_mouse_cursors;
extern int imgui_font_size1;
extern int imgui_font_size2;
extern int imgui_font_size3;
extern int proggy_clean_default;
extern int use_custom_fonts;
extern int enable_script_subfolders;
extern int subfolder_sets_script_directory;
extern int check_for_updates;
extern std::string skipped_update_version;
extern long long remind_update_after_epoch;
extern std::string imgui_custom_font1;
extern std::string imgui_custom_font2;
extern std::string imgui_custom_font3;
extern XPLMMenuID FlyWithLuaMenuId;
extern int ReferenceManualCheckedPosition;
extern int LuiGeeGuideCheckedPosition;
extern int ModernXplmGuideCheckedPosition;
extern int DevConsoleCheckedPosition;

// Canonical X-Plane commands for UI buttons (invoked via EnqueueFollowupCommand
// from ImGui draw callbacks so business logic runs cleanly at the top of the
// next flight-loop callback rather than inside an ImGui draw callback).
extern XPLMCommandRef MyReloadScriptsCommand;
extern XPLMCommandRef MyToggleDevConsoleCommand;
extern XPLMCommandRef MyToggleMacroBrowserCommand;
void EnqueueFollowupCommand(XPLMCommandRef cmd);

struct MacroSummary {
    int index = -1;
    std::string name;
    bool isSwitch = false;
    bool isATC = false;
    bool isChecked = false;
    bool hasCommandRef = false;
};

std::vector<MacroSummary> GetMacroSummaries();
void TriggerMacroByIndex(int index);
void RebuildAllMacroMenus();
int GetEffectiveMacrosPerMenu();
}

#endif
