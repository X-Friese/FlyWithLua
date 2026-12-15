/*
 *   Floating Windows with imgui integration for FlyWithLua
 *   Copyright (C) 2018 Folke Will <folko@solhost.org>
 *   Released as public domain code.
 *
 */
#ifndef FLOATINGWINDOWS_FWLINTEGRATION_H_
#define FLOATINGWINDOWS_FWLINTEGRATION_H_

#include <memory>
#include <string>
#include "lua.hpp"

// globals for imgui lua bindings
extern lua_State* lState;
void LoadImguiBindings();

namespace flwnd {

class FloatingWindow;

void initFloatingWindowSupport();
void deinitFloatingWindowSupport();
void onFlightLoop();
void processPendingWindowActions();
bool FindAndQuarantine (lua_State *L);
FloatingWindow* GetValidFloatingWindow(void* ptr);
void RegisterManagedFloatingWindow(const std::shared_ptr<FloatingWindow>& wnd);
float GetActiveLuaChromeTopRightInset();

// Built-in native C++ documentation window(s) owned by FlyWithLua itself
void OpenBuiltInReferenceManual();
void ToggleBuiltInReferenceManual();
bool IsBuiltInReferenceManualVisible();
void OpenBuiltInLuiGeeGuide();
void ToggleBuiltInLuiGeeGuide();
bool IsBuiltInLuiGeeGuideVisible();
void OpenBuiltInModernXplmGuide();
void ToggleBuiltInModernXplmGuide();
bool IsBuiltInModernXplmGuideVisible();
void OpenBuiltInFontGuide();
void OpenBuiltInSubfoldersGuide();
bool TryOpenBuiltInGuideForLink(const std::string& rawLink);
void CloseBuiltInDocWindows();
void SyncBuiltInDocMenuCheckmarks();
void SaveAndCloseBuiltInDocWindowsForReload();
void RestoreBuiltInDocWindowsAfterReload();

// Passive 2D HUD overlay (ImgOverlayWindow) for modernized bubble() / big_bubble() / huge_bubble()
void beginOverlayImmediateFrame();
void commitOverlayImmediateFrame();
void clearOverlayImmediate();

}

#endif /* FLOATINGWINDOWS_FWLINTEGRATION_H_ */
