#ifndef FWL_DEV_CONSOLE_H_
#define FWL_DEV_CONSOLE_H_

#include <string>

namespace flywithlua {
namespace devcon {

// Thread-safe append called from flywithlua::logMsg() to mirror all FlyWithLua
// diagnostic, error, warning, and info messages into the in-memory ring buffer.
void AppendLog(const std::string& message);

enum class ConsolePrintLevel {
    ConsoleIO = 0,
    Info      = 1,
    Warning   = 2,
    Error     = 3
};

// Thread-safe append directly into the Developer Console's Console I/O stream
// (never hidden by the Info filter and never automatically written to Log.txt).
void AppendConsoleIO(const std::string& message);

// Thread-safe append directly into the Developer Console with an explicit severity level
// (does not automatically write to Log.txt or trigger error auto-open).
// When styled == true, inline ImGee StyledText XML tags (<key>, <pill>, <badge>, <b>,
// <code>, <color=...>) are rendered visually while Filter, Copy, and Log.txt use plain text.
void AppendConsoleMessage(const std::string& message,
                          ConsolePrintLevel level = ConsolePrintLevel::ConsoleIO,
                          bool styled = false);

// Strips inline StyledText XML tags (<key>, <pill>, <b>, etc.) to clean plain text.
std::string StripStyledTags(const std::string& message);

// Inserts a full-width visual divider banner in the Developer Console log
// viewport (visible regardless of Info/Warning/Error filter checkboxes, and
// without polluting Log.txt) whenever Lua scripts are reloaded.
void AppendReloadDivider(int runNumber);

// Called from XPluginEnable() after preferences and menus are initialized.
void OnPluginEnable();

// Main-thread per-frame tick (called from MyEveryFrameLoopCallback outside any
// ImGui draw callback): runs deferred engine/REPL actions, handles auto-open
// on Lua error, refreshes quarantined-script count periodically, and syncs VR
// and menu checkmarks.
void OnFlightLoopTick();

// Open, close, or toggle the native C++ Developer Console & Lua REPL window.
void OpenWindow();
void OpenWindowAndFocusPrompt();
void AppendLegacyEnterCodeNotice();
void CloseWindow();
void ToggleWindow();
bool IsWindowOpen();

// Syncs the Plugins -> FlyWithLua -> "Developer Console" menu checkmark.
void SyncMenuCheckmark();

// Called after ReadAllScriptFiles() completes so the Quarantine dropdown stays
// immediately up to date regardless of whether reload came from menu, command,
// or UI button.
void OnScriptsReloaded();

} // namespace devcon
} // namespace flywithlua

#endif // FWL_DEV_CONSOLE_H_
