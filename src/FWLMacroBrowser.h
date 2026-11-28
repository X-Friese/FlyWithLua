#ifndef FWL_MACRO_BROWSER_H_
#define FWL_MACRO_BROWSER_H_

namespace flywithlua {
namespace macrobrowser {

// Called from XPluginEnable() to reset transient state.
void OnPluginEnable();

// Main-thread per-frame tick (called from MyEveryFrameLoopCallback outside any
// ImGui draw callback): executes deferred macro triggers, menu pagination
// rebuilds, and VR syncing.
void OnFlightLoopTick();

// Open, close, or toggle the native C++ Searchable Macros Browser window.
void OpenWindow();
void CloseWindow();
void ToggleWindow();
bool IsWindowOpen();

} // namespace macrobrowser
} // namespace flywithlua

#endif // FWL_MACRO_BROWSER_H_
