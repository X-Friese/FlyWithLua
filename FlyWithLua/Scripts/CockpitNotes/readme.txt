================================================================================
FlyWithLua CockpitNotes (v1.2.0)
================================================================================
An interactive in-cockpit Markdown scratchpad and flight notes system for
X-Plane 12 and X-Plane 11 flight operations (requires FlyWithLua 2.8.23+;
self-decorated Glass HUD chrome supported on FlyWithLua 2.8.25+).

Features:
- Modern self-decorated window chrome (decoration = 3) with live Glass HUD
  translucency toggle and opacity slider (25%-95%), Pop-Out / Pop-In geometry
  sync, and automatic fallback on older FlyWithLua builds.
- Live Markdown text editor with Write, Split, and Preview modes.
- 5-theme ImGee SelectPulldown selector (Charcoal, Rusty, ImGui Dark,
  ImGui Classic, and Paper Light) with mouse-wheel cycling.
- Native in-cockpit file picker and modal Open / Save As dialogs with
  per-window relative base directory resolution for local images and links.
- GFM tables, checklists, callout blocks ([!NOTE], [!TIP], [!CAUTION]),
  and avionics status pills/badges.
- Tactile font scaling from 50% to 200%.

Usage:
- Access via Plugins -> FlyWithLua -> FlyWithLua Macros -> Cockpit Notes: Toggle
- Or bind command 'FlyWithLua/CockpitNotes/toggle' to a key or joystick button.
- Note files are saved in FlyWithLua/Scripts/CockpitNotes/notes/.

Repository & Support:
https://github.com/slgoldberg/FlyWithLua-CockpitNotes
