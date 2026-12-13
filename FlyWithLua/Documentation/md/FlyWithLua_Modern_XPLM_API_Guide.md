<!-- NOTE: This Markdown (.md) file is the source document used by FlyWithLua's built-in in-sim documentation viewer and PDF generator. -->
<!-- For standalone reading outside X-Plane, please open the formatted PDF version at FlyWithLua/Documentation/Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf instead. -->
<!-- doc-style-pdf: preset=reference -->
<!-- doc-style-ui: h1-scale=1.28 h2-scale=1.15 h3-scale=1.04 h4-scale=1.00 -->

# FlyWithLua Modern XPLM SDK API Guide

**FlyWithLua 2.9.0+ -- Powered by DynaXPLM (XPLM 200 through XPLM 440+)**  
*Developer Reference for Hardened DataRef Accessors, Reload-Safe Custom Menus, Plugin Queries, Live Weather, and Multi-Device FMS Flight Plans*

> **December 2026**  
> **Authors:** Steven L. Goldberg (`@slgoldberg`) and the FlyWithLua Team  
> **Compatibility:** Single universal binary across **X-Plane 11.20+ (`XPLM 301`)** and **X-Plane 12.0 - 12.4.4+ (`XPLM 400 - 440+`)**

---

## 1. Overview & Single-Binary Compatibility

FlyWithLua **v2.9.0+** hardens Carsten's classic `XPLMDataAccess` wrappers and adds direct, reload-safe Lua bindings for modern X-Plane SDK entrypoints -- eliminating the need for fragile LuaJIT `ffi` C declarations and raw pointer management for common tasks like custom `Plugins` menus, byte/string DataRefs, DataRef introspection, live METAR/weather queries, multi-device FMS flight plans, and live hardware modifier keys.

All `XPLM 400 - 440+` APIs are resolved dynamically at runtime via **`DynaXPLM`** (`XPLMFindSymbol()`) with zero load-time import-table coupling and version-matched `structSize` handling:
- **On X-Plane 12:** Every supported `XPLM 400 / 410 / 420 / 440` function activates automatically (including version-extended fields on XP 12.1.4+ and XP 12.4.4+).
- **On X-Plane 11:** The exact same `FlyWithLua.xpl` loads cleanly; calling an XP12-only function gracefully returns `nil` (or `false` / no-op) instead of failing to load or crashing.

### Runtime Capability Queries
- **`xp_ver, xplm_ver, host_id = XPLMGetVersions()`** -- Returns numeric X-Plane version (e.g. `11550`, `12441`), XPLM SDK version (e.g. `301`, `400`, `410`, `420`, `440`), and host application ID (`1` = X-Plane).
- **`available = XPLMHasSymbol(symbol_name)`** -- Returns `true` if the named XPLM C symbol exists in the running X-Plane host (via `XPLMFindSymbol`).

```lua
local xp_ver, xplm_ver = XPLMGetVersions()
if xplm_ver >= 400 and XPLMHasSymbol("XPLMGetMETARForAirport") then
    logMsg("KLAS METAR: " .. (XPLMGetMETARForAirport("KLAS") or "N/A"))
end
```

---

## 2. Hardened `XPLMDataAccess` APIs (Classic + XPLM 400)

### Safety & Array Improvements in v2.8.26+
All classic `XPLMGetData*` and `XPLMSetData*` wrappers have been hardened while preserving 100% backwards compatibility with existing Lua scripts:
- **Null-Handle & Type Guards:** Every getter and setter validates non-null `XPLMDataRef` handles and checks `XPLMGetDataRefTypes(ref)` before reading (and `XPLMCanWriteDataRef(ref)` before writing), returning `0` / `{}` / no-op on mismatched or read-only DataRefs instead of invoking missing callbacks on third-party plugins.
- **No More 100-Element Limit:** `XPLMGetDatavi`, `XPLMGetDatavf`, `XPLMSetDatavi`, and `XPLMSetDatavf` now use dynamic buffers (up to 1,048,576 elements) instead of the legacy 100-element cap.
- **Bounds Clamping & True Element Counts:** Negative offsets/counts are rejected cleanly, slices are clamped to the DataRef's real array size, and `XPLMGetDatavi`/`XPLMGetDatavf` only populate the actual number of elements returned by X-Plane (no silent zero-padding past array bounds).
- **1-Argument Array Length Query:** Calling `XPLMGetDatavi(ref)` or `XPLMGetDatavf(ref)` with a single argument returns the array's total element count (`integer`).
- **Optional Native 1-Based Lua Array Mode (`one_based = true`):** Pass `true` as the optional final boolean argument to `XPLMGetDatavi`, `XPLMGetDatavf`, `XPLMSetDatavi`, or `XPLMSetDatavf` to read into and write from standard 1-based Lua arrays (`{ [1] .. [count] }`) where `#t`, `ipairs(t)`, and standard Lua literals (`{ 0.25, 0.75 }`) work directly with no manual index shifting.

> [!NOTE]
> **Table Indexing Compatibility:** When `one_based` is omitted or `false` (default), `XPLMGetDatavi(ref, start, count)` / `XPLMGetDatavf(ref, start, count)` and `XPLMSetDatavi(ref, tbl, start, count)` / `XPLMSetDatavf(ref, tbl, start, count)` retain FlyWithLua's original `t[start + i]` table keys (**0-based** when `start == 0`) so existing scripts continue working unchanged. Pass `true` as the final argument in new scripts for native 1-based Lua arrays (`t[1 + i]`). (The XPLM 400 `XPLMGetDataRefsByIndex()` always returns a standard 1-based Lua array.)

```lua
local ref = XPLMFindDataRef("sim/cockpit2/engine/actuators/throttle_ratio")
local len = XPLMGetDatavf(ref)                  -- 1-arg form returns total array length

-- 1) Recommended (v2.8.26+): native 1-based Lua arrays (one_based = true)
--    Works directly with #t, ipairs(t), and plain Lua literals like { 0.25, 0.75 }!
local t = XPLMGetDatavf(ref, 0, 2, true)        -- X-Plane [0..1] -> Lua { [1]=eng0, [2]=eng1 }
for i = 1, #t do
    t[i] = 0.50
end
XPLMSetDatavf(ref, t, 0, #t, true)              -- Lua [1..2] -> X-Plane [0..1]

--    Non-zero slice with one_based = true (reads/writes X-Plane [2..3] via Lua [1..2]):
XPLMSetDatavf(ref, { 1.0, 1.0 }, 2, 2, true)

-- 2) Legacy default (one_based omitted or false): X-Plane index keys [start .. start+count-1]
--    When start == 0, keys are 0-based ({ [0] = eng0, [1] = eng1 }), so specify [0] explicitly:
local legacy = XPLMGetDatavf(ref, 0, 2)         -- { [0] = eng0, [1] = eng1 }
legacy[0] = 0.25
legacy[1] = 0.75
XPLMSetDatavf(ref, legacy, 0, 2)
```

### Complete `XPLMDataAccess` Function Reference

| Function | Tier | Returns / Behavior |
| :--- | :--- | :--- |
| `XPLMFindDataRef(name)` | XPLM 200 | `ref` (lightuserdata) or `nil` (no longer truncated at 256 bytes). |
| `XPLMGetDataRefTypes(ref)` | XPLM 200 | Bitmask of `xplmType_*` constants (`0` if null). |
| `XPLMCanWriteDataRef(ref)` | XPLM 200 | `bool` (`false` if read-only or `nil`). |
| `XPLMIsDataRefGood(ref)` | XPLM 200 | `bool` (`true` if valid and not orphaned). |
| `XPLMGetDatai(ref)` / `f` / `d` | XPLM 200 | Scalar `number` (`0` on type mismatch). |
| `XPLMSetDatai(ref, val)` / `f` / `d` | XPLM 200 | Writes scalar if writable & type-matched; syncs `dataref()` vars. |
| `XPLMGetDatavi(ref [, start, count [, one_based]])` | XPLM 200 | Total length (`int`) with 1 arg; table `{ [start+i] = val }` by default, or native 1-based `{ [1..n] }` when `one_based = true`. |
| `XPLMGetDatavf(ref [, start, count [, one_based]])` | XPLM 200 | Total length (`int`) with 1 arg; table `{ [start+i] = val }` by default, or native 1-based `{ [1..n] }` when `one_based = true`. |
| `XPLMSetDatavi(ref, tbl, start, count [, one_based])` | XPLM 200 | Writes clamped integer slice from `tbl[start + i]` (default) or `tbl[1 + i]` when `one_based = true`. |
| `XPLMSetDatavf(ref, tbl, start, count [, one_based])` | XPLM 200 | Writes clamped float slice from `tbl[start + i]` (default) or `tbl[1 + i]` when `one_based = true`. |
| `XPLMGetDatab(ref [, offset, max [, raw]])` | XPLM 200 | Reads byte/string DataRef -> `str, bytes_read`. Pass `max = 0` to query capacity; pass `raw = true` (or 2-arg `XPLMGetDatab(ref, true)`) to preserve embedded NUL bytes. |
| `XPLMSetDatab(ref, str [, offset [, count]])` | XPLM 200 | Writes string/bytes to a `xplmType_Data` DataRef. At `offset = 0` without explicit `count`, appends a NUL terminator so shorter strings cleanly overwrite longer ones. |
| `XPLMCountDataRefs()` | XPLM 400 | Total registered DataRefs (`int`), or `nil` on XP11. |
| `XPLMGetDataRefsByIndex(offset, count)` | XPLM 400 | 1-based Lua array of `XPLMDataRef` handles, or `nil` on XP11. |
| `XPLMGetDataRefInfo(ref)` | XPLM 400 | Table `{ name, type, writable, owner }`, or `nil` on XP11 / invalid ref. |

### Global DataRef Type Constants
`xplmType_Unknown` (`0`), `xplmType_Int` (`1`), `xplmType_Float` (`2`), `xplmType_Double` (`4`), `xplmType_FloatArray` (`8`), `xplmType_IntArray` (`16`), `xplmType_Data` (`32`).

```lua
local acf_icao_ref = XPLMFindDataRef("sim/aircraft/view/acf_ICAO")
if acf_icao_ref then
    local icao = XPLMGetDatab(acf_icao_ref)
    local info = XPLMGetDataRefInfo(acf_icao_ref) -- XP12+
    if info then
        logMsg(string.format("%s = '%s' (writable=%s, owner=%d)",
            info.name, icao, tostring(info.writable), info.owner))
    end
end
```

---

## 3. Reload-Safe Custom X-Plane Menus (`XPLMMenus`)

Scripts can now create their own submenus directly under X-Plane's **Plugins** menu (or top-level menu bar, plus nested submenus) using standard XPLM menu calls -- with **zero raw C pointers** and **automatic teardown** on `Reload all Lua script files` and plugin disable.

### Safety Guarantees
- **Automatic Reload Cleanup:** Before FlyWithLua closes the Lua VM on script reload or plugin disable, all script-created submenus are destroyed leaf-before-parent, all script-added root items under `Plugins` are removed in descending index order, and all callback/item references are cleanly released.
- **Built-In Menu Protection:** FlyWithLua's own `Plugins > FlyWithLua` entry (index `0`) is strictly protected -- scripts cannot rename, disable, remove, clear, or hijack it.
- **Arbitrary Lua Refs & Closures:** `handler` may be a Lua function `function(menu_ref, item_ref)`, a global function name, or a Lua code snippet. `menu_ref` and `item_ref` may be any Lua value (table, string, number, boolean). DataRefs are synchronized automatically around every menu click.

### Function & Constant Reference
- **Constants:** `xplm_Menu_NoCheck` (`0`), `xplm_Menu_Unchecked` (`1`), `xplm_Menu_Checked` (`2`).
- `menu = XPLMFindPluginsMenu()` / `XPLMFindAircraftMenu()` *(Note: X-Plane returns `nil` for `XPLMFindAircraftMenu()` on global plugins like FlyWithLua.)*
- `menu = XPLMCreateMenu(name [, parent_menu [, parent_item_idx [, handler [, menu_ref]]]])`
- `idx = XPLMAppendMenuItem(menu, item_name [, item_ref])`
- `idx = XPLMAppendMenuItemWithCommand(menu, item_name, cmd_ref_or_path_str)` -- Accepts either an `XPLMCommandRef` handle from `XPLMFindCommand()` **or** a command path string directly!
- `XPLMAppendMenuSeparator(menu)` *(script-created menus only)*
- `XPLMSetMenuItemName(menu, idx, new_name)`
- `XPLMCheckMenuItem(menu, idx, check_state_or_bool)` -- Sets the check state: `0` (`xplm_Menu_NoCheck`, no checkmark slot), `1` (`xplm_Menu_Unchecked`, unchecked), or `2` (`xplm_Menu_Checked`, checked); also accepts boolean `true` (`2` / checked) or `false` (`1` / unchecked).
- `state = XPLMCheckMenuItemState(menu, idx)` -- Returns an integer matching `XPLMMenuCheck`: `0` (`xplm_Menu_NoCheck`), `1` (`xplm_Menu_Unchecked`), or `2` (`xplm_Menu_Checked`).
- `XPLMEnableMenuItem(menu, idx, enabled_bool_or_int)`
- `XPLMRemoveMenuItem(menu, idx)`
- `XPLMClearAllMenuItems(menu)` / `XPLMDestroyMenu(menu)`

```lua
local plugins = XPLMFindPluginsMenu()
local slot    = XPLMAppendMenuItem(plugins, "My Cockpit Utility")
local menu    = XPLMCreateMenu("My Cockpit Utility", plugins, slot, function(mref, iref)
    if iref == "toggle_auto" then
        local cur = XPLMCheckMenuItemState(mref.menu, mref.auto_idx)
        XPLMCheckMenuItem(mref.menu, mref.auto_idx, cur ~= xplm_Menu_Checked)
    end
end)

-- Pass state via menu_ref or closure upvalues:
local auto_idx = XPLMAppendMenuItem(menu, "Auto-Sync Enabled", "toggle_auto")
XPLMCheckMenuItem(menu, auto_idx, true)
XPLMAppendMenuSeparator(menu)
XPLMAppendMenuItemWithCommand(menu, "Reload FlyWithLua Scripts", "FlyWithLua/debugging/reload_scripts")
```

---

## 4. Plugin Introspection (`XPLMPlugin`, XPLM 200)

Stateless, read-only queries for detecting sibling X-Plane plugins without FFI:
- `count = XPLMCountPlugins()`
- `plugin_id = XPLMGetNthPlugin(index_0_based)` (`XPLM_NO_PLUGIN_ID` = `-1` if out of range)
- `plugin_id = XPLMFindPluginBySignature(signature)` (`-1` if not loaded)
- `enabled = XPLMIsPluginEnabled(plugin_id) -> bool`
- `name, file_path, signature, description = XPLMGetPluginInfo(plugin_id)` (`nil` if `plugin_id < 0`)
- Global constant: `XPLM_NO_PLUGIN_ID` (`-1`).

```lua
local abc_id = XPLMFindPluginBySignature("net.slgoldberg.a-better-camera")
if abc_id ~= XPLM_NO_PLUGIN_ID and XPLMIsPluginEnabled(abc_id) then
    local name, _, sig = XPLMGetPluginInfo(abc_id)
    logMsg("Detected active plugin: " .. name .. " (" .. sig .. ")")
end
```

---

## 5. Live Weather & METAR (`XPLMWeather`, XPLM 400 / 420 / 440)

Dynamically resolved via `DynaXPLM` with automatic `structSize` matching for XP 12.0 (`400`), XP 12.1.4+ (`420`), and XP 12.4.4+ (`440`):
- **`metar = XPLMGetMETARForAirport(icao)`** -- Returns the current airport METAR string (empty string if unavailable; `nil` on XP11).
- **`wx = XPLMGetWeatherAtLocation(lat, lon, alt_m)`** -- Returns a Lua table of live weather at `(lat, lon, alt_m)` (or `nil` on XP11 / no weather data):
  - **XPLM 400+ scalars:** `temperature_alt`, `dewpoint_alt`, `pressure_alt`, `precip_rate_alt`, `wind_dir_alt`, `wind_spd_alt`, `turbulence_alt`, `wave_height`, `wave_length`, `wave_dir`, `wave_speed`, `visibility`, `precip_rate`, `thermal_climb`, `pressure_sl`.
  - **XPLM 400+ arrays (1-based):**
    - `wind_layers[1..13]` -- each `{ alt_msl, speed, direction, gust_speed, shear, turbulence }`
    - `cloud_layers[1..3]` -- each `{ cloud_type, coverage, alt_top, alt_base }`
  - **XPLM 420+ (XP 12.1.4+):** `temp_layers[1..13]`, `dewp_layers[1..13]`, `troposphere_alt`, `troposphere_temp`, `age`, `radius_nm`, `max_altitude_msl_ft`.
  - **XPLM 440+ (XP 12.4.4+):** `snow_coverage_pct`.
- **Constants:** `XPLM_NUM_WIND_LAYERS` (`13`), `XPLM_NUM_CLOUD_LAYERS` (`3`), `XPLM_NUM_TEMPERATURE_LAYERS` (`13`), `XPLM_WIND_UNDEFINED_LAYER` (`-1`), `XPLM_TEMP_UNDEFINED_LAYER` (`-274`).

```lua
local wx = XPLMGetWeatherAtLocation(LATITUDE, LONGITUDE, ELEVATION)
if wx then
    logMsg(string.format("OAT: %.1f C | Wind: %.0f deg @ %.1f m/s | QNH: %.1f hPa",
        wx.temperature_alt, wx.wind_dir_alt, wx.wind_spd_alt, wx.pressure_sl))
end
```

---

## 6. Multi-Device FMS Flight Plans (`XPLMNavigation`, XPLM 410)

All 13 XP12 multi-device FMS flight-plan functions are dynamically resolved via `DynaXPLM` (returning `nil` / `false` / no-op on XP11 or XP 12.0):
- **Flight Plan Constants:** `xplm_Fpl_Pilot_Primary` (`0`), `xplm_Fpl_CoPilot_Primary` (`1`), `xplm_Fpl_Pilot_Approach` (`2`), `xplm_Fpl_CoPilot_Approach` (`3`), `xplm_Fpl_Pilot_Temporary` (`4`), `xplm_Fpl_CoPilot_Temporary` (`5`).
- **Queries:**
  - `count = XPLMCountFMSFlightPlanEntries(fpl)`
  - `idx = XPLMGetDisplayedFMSFlightPlanEntry(fpl)` / `XPLMGetDestinationFMSFlightPlanEntry(fpl)`
  - `nav_type, id_str, nav_ref, alt_ft, lat, lon = XPLMGetFMSFlightPlanEntryInfo(fpl, idx)`
- **Edits & Direct-To:**
  - `XPLMSetDisplayedFMSFlightPlanEntry(fpl, idx)` / `XPLMSetDestinationFMSFlightPlanEntry(fpl, idx)` / `XPLMSetDirectToFMSFlightPlanEntry(fpl, idx)`
  - `XPLMSetFMSFlightPlanEntryInfo(fpl, idx, nav_ref, alt_ft)`
  - `XPLMSetFMSFlightPlanEntryLatLon(fpl, idx, lat, lon, alt_ft)`
  - `XPLMSetFMSFlightPlanEntryLatLonWithId(fpl, idx, lat, lon, alt_ft, id_str)`
  - `XPLMClearFMSFlightPlanEntry(fpl, idx)`
- **Load / Save `.fms` Strings:**
  - `ok = XPLMLoadFMSFlightPlan(device_idx, fms_string)`
  - `fms_string = XPLMSaveFMSFlightPlan(device_idx)`

---

## 7. Live Modifier Keys, Utilities (`XPLM 440`) & Reload Safety

- **`flags, shift, ctrl, alt, is_live = get_modifier_keys([fall_back])` / `XPLMGetModifierKeys([fall_back])`** -- Queries live hardware modifier keys at any time (flight loops, commands, ImGui callbacks -- not restricted to `do_on_keystroke`), returning the `XPLMKeyFlags` bitmask (`xplm_ShiftFlag` = `1`, `xplm_OptionAltFlag` = `2`, `xplm_ControlFlag` = `4`, `xplm_CapsLockFlag` = `32`) plus convenience booleans (`shift`, `ctrl`, `alt`, `is_live`).
  - `get_modifier_keys([fall_back])` (and `imgui.GetModifierKeys([fall_back])` / `imgui.get_modifier_keys([fall_back])`) defaults to `fall_back = true` (native `XPLMGetModifierKeys()` on XP 12.4.4+ with live OS fallback on older X-Plane builds; pass `false` for strict XPLM 440-only behavior).
  - `XPLMGetModifierKeys([fall_back])` defaults to `fall_back = false` (strict XPLM 440 semantics -- returns `nil` on pre-12.4.4 X-Plane unless `true` is passed).
- **`status = XPLMGetProLicenseStatus()`** -- Returns `xplm_ProLicense_Unknown` (`0`), `xplm_ProLicense_NotLicensed` (`1`), or `xplm_ProLicense_Licensed` (`2`) (dynamically resolved via `DynaXPLM`; returns `xplm_ProLicense_Unknown` on older X-Plane builds).
- **AI Aircraft / FFI Reload Hardening:** On `Reload Scripts` and plugin disable, FlyWithLua defensively calls `XPLMReleasePlanes()` before `lua_close()` so any third-party script that called `XPLMAcquirePlanes()` via LuaJIT FFI cannot leave a dangling C callback pointing into a closed Lua VM.
