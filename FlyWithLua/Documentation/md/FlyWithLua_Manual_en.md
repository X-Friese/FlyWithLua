# FlyWithLua NG+ Reference Manual

<!-- NOTE: This Markdown (.md) file is the source document used by FlyWithLua's built-in in-sim documentation viewer and PDF generator. -->
<!-- For standalone reading outside X-Plane, please open the formatted PDF version at FlyWithLua/Documentation/FlyWithLua_Manual_en.pdf instead. -->
<!-- doc-style-pdf: preset=reference toc=2 -->
<!-- doc-style-ui: h1-scale=1.28 h2-scale=1.15 h3-scale=1.04 h4-scale=1.00 -->

<img src="../images/manual/FlyWithLua_logo.jpg" align="right" width="270" alt="FlyWithLua Logo" nocaption />

**Version:** FlyWithLua NG+ v2.9.0 (X-Plane 12 & X-Plane 11 -- macOS, Linux, Windows)  
**Updated:** December 10, 2026  
**Authors:** Carsten Lynker & William R. Good *(with contributions from Steven L. Goldberg and the FlyWithLua community)*

**Companion Guides Included in `FlyWithLua/Documentation/Guides/`:**
- [FlyWithLua Modern XPLM API Guide](../Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf)  
  *(also live in-sim: `Plugins > FlyWithLua > Modern XPLM API Guide`)*
- [FlyWithLua LuiGee UX Guide](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf)  
  *(also live in-sim: `Plugins > FlyWithLua > LuiGee UX Guide`)*
- [FlyWithLua Dear ImGui Font Guide](../Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf)
- [FlyWithLua Script Subfolders & SkunkCrafts Guide](../Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf)

*(Historical tutorials and specialty manuals live in `FlyWithLua/Documentation/Examples/`.)*

<br clear="all"/>

---

## 1. Using the Plugin

### 1.1 What's needed
To use FlyWithLua, you will need following:

1. The plugin itself.
2. A nice text editor ([VIM](http://www.vim.org/), [GNU Emacs](http://www.gnu.org/software/emacs/), [Notepad++](http://notepad-plus-plus.org/), ...).
3. The plugin "[DataRefTool (DRT)](https://datareftool.com/)" (optional, but strongly recommended for searching and inspecting live DataRefs and Commands).
4. Some skills in programming [Lua](http://www.lua.org) (FlyWithLua uses [LuaJIT 2.1](http://luajit.org/) across macOS, Linux, and Windows, compatible with Lua 5.1).
5. Knowledge about [X-Plane DataRefs](https://developer.x-plane.com/datarefs/) (also listed locally in X-Plane's `Resources/plugins/DataRefs.txt` and `Resources/plugins/Commands.txt`).

---

### 1.2 Where to Download FlyWithLua & How to Get Updates
**FlyWithLua NG+** is the single unified, supported edition of FlyWithLua for **X-Plane 12 and X-Plane 11** across **macOS (Universal 2: Apple Silicon + Intel), Linux, and Windows** (older legacy flavors such as "Core" and "Complete" have been retired).

- **Official Download:** Download the latest release package from the [FlyWithLua NG+ Download Page on X-Plane.org](https://forums.x-plane.org/index.php?/files/file/82888-flywithlua-ng-next-generation-plus-edition-for-x-plane-12-win-lin-mac/).
- **Automatic Updates (SkunkCrafts Updater):** FlyWithLua NG+ includes built-in support for the free [SkunkCrafts Updater v4](https://updater.skunkcrafts.com) with two release channels:
  - **`Stable`** -- The thoroughly battle-tested baseline release (ideal if you prefer maximum stability).
  - **`Latest`** -- The newest official release with the latest features and fixes.

By default, FlyWithLua also checks your chosen channel at startup and notifies you when a newer version is available (`CheckForUpdates = 1` in `fwl_prefs.ini`). See [Documentation/Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf](../Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf) for full details.
- **Community Support:** If you run into a problem, please check that you are on the latest version and post a description along with your `Log.txt` and `FlyWithLua_debug.txt` in the [FlyWithLua HelpMe Support Forum](https://forums.x-plane.org/index.php?/forums/forum/335-help-me-i-have-a-problem-with-flywithlua/).
- **Open Source (MIT License):** The full C/C++ source code is published on GitHub at [github.com/sparker256/FlyWithLua](https://github.com/sparker256/FlyWithLua) (continuing Carsten Lynker's original open-source project). FlyWithLua is published under the MIT license -- years of hard work are our free gift to the X-Plane community. Use it with respect and honor.

---

### 1.3 Installation
To use the plugin, just copy the complete folder `FlyWithLua` into X-Plane's main plugin folder. The main plugin folder looks like this:

`"/path/to/X-Plane 12/Resources/plugins/"` *(A single FlyWithLua NG+ binary works on both X-Plane 12 and X-Plane 11. On Linux, FMOD and GLUT are loaded dynamically at runtime so no manual copying of `libfmod` or installation of `freeglut3` is required.)*

When the plugin starts up, there must be a folder named

`"/path/to/X-Plane 12/Resources/plugins/FlyWithLua/Scripts/"` *(If you rename the plugin, it will stop working. So never change its folder name.)*

with at least one file in it (no matter if it is a Lua script or not). When you copy the complete folder, you will start with two subfolders, `Scripts` and `Scripts (disabled)`. All scripts inside the `Scripts` folder will be run automatically by the plugin.

Starting with version 2.9.0, FlyWithLua also supports **1-level script subfolders** inside `Scripts/` (for example `Scripts/MyAddon/MyAddon.lua`) so standalone add-ons and SkunkCrafts Updater packages can live in their own directories. This behavior is enabled by default and can be configured via `EnableScriptSubfolders` and `SubfolderSetsScriptDirectory` in `fwl_prefs.ini`. FlyWithLua also ships with built-in **SkunkCrafts Updater** support (`Stable` and `Latest` channels) and startup update notifications (`CheckForUpdates`). For full details, see:

[Documentation/Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf](../Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf)

When the plugin starts, it loads and executes all valid Lua script files inside the `Scripts` folder. Only files ending with `.lua`, `.fwl`, or `.lua64` (case-insensitive, e.g., `.Lua`, `.LUA`, `.FWL`) are loaded and executed. Any file whose name begins with a dot (`.`, such as hidden files or macOS metadata files) or ends with another extension (such as `.disabled` or `.ignored`) is ignored completely.

For 1-level subfolders inside `Scripts/` (enabled by default via `EnableScriptSubfolders = 1`), FlyWithLua loads the script matching the folder's base name (for example `Scripts/MyAddon/MyAddon.lua`), or all valid scripts inside the subfolder if a `skunkcrafts_updater.cfg` file is present. Subfolders whose name ends with `(disabled)` or `[disabled]`, or that contain an exclusion marker file (`.no_run`, `.norun`, `.disabled`, or `no_run.txt`), are skipped automatically.

In other words, you can disable a script using any of the following methods:

1. Change the file's extension (after the `.`) to anything not in the list above (for example `.lua.disabled` or `.lua.ignored`).
2. Mark the file as hidden by adding a leading dot (`.`) at the start of its filename (or, for a script subfolder, rename it to end with `(disabled)` or drop an empty `.disabled` / `.no_run` file inside it).
3. Move the script (or subfolder) out of `Scripts` and into another folder such as `Scripts (disabled)`.

I prefer the last way, so you find the folder `Scripts (disabled)` filled with examples. All these examples may produce an enormous frustration, if you just copy them into the "active" folder. They may redefine your joystick setting for example. So be very carefully and modify them before usage. Lua scripts are a powerful weapon!

---

### 1.4 How to interact with Lua
Starting with version 2.9.0, FlyWithLua includes a built-in **Developer Console** (`Plugins > FlyWithLua > Developer Console`, or command `FlyWithLua/dev_console/toggle`) with an interactive `lua>` prompt at the bottom of the window. Simply open the Developer Console, click the `lua>` input box, and type any Lua statement (no special prefix needed). Try the following code:
<!-- vspace-ui: 8 -->
```lua
print(2+3)
```
<!-- vspace-ui: 8 -->
If everything is working, Lua will immediately print `5` right into the Developer Console log (and into `Log.txt`). See the **Debugging** section for more Developer Console features, including command history, filtering, and multi-line input.

So FlyWithLua is a little pocket calculator? Hmm, why not. But this is not the main purpose of the plugin. FlyWithLua was made to interact with DataRefs.

---

### 1.5 Lua variables and DataRefs
Lua can handle variables. Try typing these lines one at a time into the Developer Console's `lua>` prompt:
<!-- vspace-ui: 8 -->
```lua
LuaIsNice = true
print(LuaIsNice)
```
<!-- vspace-ui: 8 -->
Not very spectacular yet, so let's tell Lua to bind a variable to a DataRef:
<!-- vspace-ui: 8 -->
```lua
DataRef("battery", "sim/cockpit/electrical/battery_on", "writable")
print(battery)
```
<!-- vspace-ui: 8 -->
Wow! Lua prints out a `1` if the battery is on, or a `0` when the battery is off. That's magic! And it goes even better. Turn on your plane and type this into the Developer Console:
<!-- vspace-ui: 8 -->
```lua
battery = 0
```
<!-- vspace-ui: 8 -->
Plopp -- your plane is down. If a variable is connected to a DataRef, and you define the connection as not readonly (the third parameter of the function call was `"writable"`), all changes on the variable will be pushed to the DataRef instantly.

---

### 1.6 Writing a first config file
With the knowledge now, we can write a little config script like this:
<!-- vspace-ui: 8 -->
```lua
DataRef("pitch_nullzone", "sim/joystick/joystick_pitch_nullzone", "writable" )
pitch_nullzone = 0.0
DataRef("roll_nullzone", "sim/joystick/joystick_roll_nullzone", "writable" )
roll_nullzone = 0.0
DataRef("heading_nullzone", "sim/joystick/joystick_heading_nullzone", "writable" )
heading_nullzone = 0.0
```
<!-- vspace-ui: 8 -->
This works very well, but it is not really user friendly. So I decided to give FlyWithLua some extra functions that make the code more cheerful. The config file can be alternatively written as:
<!-- vspace-ui: 8 -->
```lua
set( "sim/joystick/joystick_pitch_nullzone",   0.0 )
set( "sim/joystick/joystick_roll_nullzone",    0.0 )
set( "sim/joystick/joystick_heading_nullzone", 0.0 )
```
<!-- vspace-ui: 8 -->
Much easier to read, isn't it?

---

### 1.7 Pre-defined variables
But what to code if you want a nullzone of 0.1 in your piston, but 0.0 in your helicopter? You can use the pre-defined variable `PLANE_ICAO`.
<!-- vspace-ui: 8 -->
```lua
-- nullzone of my little Cessna
if (PLANE_ICAO == "C172") then
   set( "sim/joystick/joystick_pitch_nullzone",   0.1 )
   set( "sim/joystick/joystick_roll_nullzone",    0.1 )
   set( "sim/joystick/joystick_heading_nullzone", 0.1 )
end
-- nullzone of my little coffee mill
if (PLANE_ICAO == "R22") then
   set( "sim/joystick/joystick_pitch_nullzone",   0.0 )
   set( "sim/joystick/joystick_roll_nullzone",    0.0 )
   set( "sim/joystick/joystick_heading_nullzone", 0.0 )
end
```

---

### 1.8 Loop Callbacks
All your code will be calculated automatically during startup, if you change the plane or position, or when you click on `Reload all Lua script files` in the plugin's main menu.

If this is not enough to you, you can generate code, that will be calculated continuously in a loop callback.

These two commands typed into the Developer Console's `lua>` prompt (one line at a time) will produce a mischievous live loop callback:
<!-- vspace-ui: 8 -->
```lua
DataRef("poslight", "sim/cockpit/electrical/nav_lights_on", "writable")
do_sometimes("poslight = 0")
```
<!-- vspace-ui: 8 -->
Now, every 10 seconds, Lua will keep turning off your navigation lights until you reload scripts. Try it out to see how it works. You will not bewitch the simulator for the rest of your life -- a simple click on `Reload all Lua script files` (or typing `:reload` in the Developer Console) will reset your magic spell.

---

### 1.9 Menu entries
Every time you get your little bird back to [Paderborn/Lippstadt (EDLP)](http://nav.vatsim-germany.org/files/edgg/charts/edlp/public/EDLP_ILS24.pdf), you want to talk to the tower controller (on frequency 133.375) to initialize your VFR approach, and want your needle pointing to PAD (on frequency 354). Maybe you want to tune in the ILS signal.

You can define an ATC menu entry to script it. This will help a lot, because the code will only be calculated if you click on the menu entry. Nobody always want to fly around Paderborn, right? Write a little file like this and name it "`EDLP_VFR_Approach.lua`".
<!-- vspace-ui: 8 -->
```lua
DataRef("COM1", "sim/cockpit/radios/com1_freq_hz", "writable")
DataRef("NAV1", "sim/cockpit/radios/nav1_freq_hz", "writable")
DataRef("ADF1", "sim/cockpit/radios/adf1_freq_hz", "writable")

add_ATC_macro("coming home", [[-- fly home to EDLP
COM1 = 13337
NAV1 = 10855
ADF1 = 354]])
```
<!-- vspace-ui: 8 -->
As the code of your macro needs more than one line, you use the double brackets `[[` and `]]` to write down a multi line string as the second argument of the function `add_ATC_macro`. So don't forget the closing normal bracket, as shown in the last line above.

---

### 1.10 Menu switches
If you want to toggle a special behavior of your simulator, defined in a script, but you do not want to rename or move the file and reload all scripts to use it or not, you can use menu entry switches.

It's just as easy as giving Lua's `add_macro` function two additional string parameters. Write a file like this and save it in `Scripts/` (for example as "`transponder_helper.lua`"):
<!-- vspace-ui: 8 -->
```lua
-- The groundspeed is in m/s (meter per second), not kn (knots), and always readonly
DataRef("groundspeed", "sim/flightmodel/position/groundspeed")
-- The transponder code is a 4-digit integer
DataRef("transponder_code", "sim/cockpit/radios/transponder_code", "writable")
-- Transponder mode (off=0,stdby=1,on=2,test=3)
DataRef("transponder_mode", "sim/cockpit/radios/transponder_mode", "writable")

-- we start in Europe most of the time
transponder_code = 7000

-- turn on your transponder when flying faster than 20 m/s (about 40 kn)
function check_transponder()
  if (transponder_help == true) then
    if ((groundspeed > 20) and (transponder_mode ~= 2)) then
      transponder_mode = 2
      XPLMSpeakString("Transponder set to active")
    end
    if ((groundspeed < 20) and (transponder_mode > 1)) then
      transponder_mode = 1
      XPLMSpeakString("Transponder set to standby")
    end
  end
end

-- check it every 10 sec
do_sometimes("check_transponder()")

-- make a switchable menu entry, default is on
add_macro("Automatically set Transponder", "transponder_help = true", "transponder_help = false", "activate")
```

<!-- pagebreak -->

## 2. Reference

### 2.1 Predefined variables
All predefined variables are readonly. If you change them, X-Plane will not recognize it.

#### 2.1.1 `PLUGIN_VERSION`
Plugin version name.

#### 2.1.2 `PLUGIN_VERSION_NO`
Plugin version number.

#### 2.1.3 `PLUGIN_VERSION_BULD`
Plugin version build date & time.

#### 2.1.4 LONGITUDE
Gives the actual longitude value in decimal as a double float value (remember Lua didn't know float but only number). As X-Plane uses the data type `double`, but the numbers in Lua are only `float`, you will get an approximation.

The value is readonly, like all predefined variables. So it isn't possible to replace the plane in it's position by changing the value.

Positive values in LONGITUDE are east, negative values are west.

#### 2.1.5 LATITUDE
This gives the latitude value of the plane's position as a decimal value. So for example seven degree thirty minutes north is represented as 7.5 (a positive value, negative values are south).

#### 2.1.6 `PLANE_ICAO`
A string holding the plane's ICAO code in it.

#### 2.1.7 `PLANE_TAILNUMBER`
The Tailnumber of the plane as a string.

#### 2.1.8 `PLANE_AUTHOR`
A string holding the plane's Author's name.

#### 2.1.9 `PLANE_DESCRIP`
A string holding the plane's Description.

#### 2.1.10 `SCREEN_WIDTH`
The screen width in pixel.

#### 2.1.11 `SCREEN_HIGHT or SCREEN_HEIGHT`
The screen hight or height in pixel.

#### 2.1.12 `MOUSE_X`
Horizontally position of the mouse pointer. Coordinates start on the left side with 0 (zero).

#### 2.1.13 `MOUSE_Y`
Vertically position of the mouse pointer. Coordinates start on the bottom side with 0 (zero).

#### 2.1.14 `LUA_RUN`
An integer value showing how often Lua was (re)started. During the very first run of Lua, its value is 1. You can use it to do things only once after X-Plane was started, and do not repeat when a new plane was loaded or the airport was changed. (Both will force a Lua restart.)

#### 2.1.15 `XPLANE_VERSION`
An integer value showing the version number of the running X-Plane simulator. For example, X-Plane 11.55 reports `11550`, and X-Plane 12.4.0 reports `12400`. To check whether your script is running on X-Plane 12 or newer, write: `if XPLANE_VERSION >= 12000 then ... end`.

#### 2.1.16 `XPLANE_HOSTID`
An integer value showing the HostID of X-Plane, an internal host identifier (usually `1` for X-Plane).

#### 2.1.17 `SDK_VERSION`
An integer value showing the X-Plane Plugin SDK (**XPSDK** / **XPLM**) version supported by the running simulator. Laminar Research maps each major/minor XPSDK release to a 3-digit XPLM version number (roughly in steps of 10 from v3.0 onward):

| **SDK_VERSION** | **XPSDK Release** | **X-Plane Era / Key Additions** |
| --- | --- | --- |
| `200` / `210` | XPSDK 2.0 -- 2.1 | X-Plane 9 / 10 baseline |
| `300` -- `303` | XPSDK 3.0 -- 3.0.3 | X-Plane 11 (11.0 -- 11.55; modern windows, VR) |
| `400` | XPSDK 4.0 (`XPLM 400`) | X-Plane 12.0+ (DataRef enumeration/info, base Weather) |
| `410` | XPSDK 4.1 (`XPLM 410`) | X-Plane 12.1+ (Multi-device FMS flight plans) |
| `420` | XPSDK 4.2 (`XPLM 420`) | X-Plane 12.1.4+ (Extended atmospheric weather layers) |
| `430` / `440` | XPSDK 4.3 -- 4.4 | X-Plane 12.3+ / 12.4.4+ (Panel Graphics, Pro license) |

Starting with FlyWithLua v2.9.0, all **XPLM 400-440+** APIs are resolved dynamically at runtime via `DynaXPLM` (`XPLMFindSymbol()`), so a single FlyWithLua binary runs safely on both X-Plane 11 (`SDK_VERSION = 303`) and X-Plane 12 (`SDK_VERSION >= 400`). Scripts can guard X-Plane 12-only calls using `if SDK_VERSION >= 410 then ... end` or `if XPLMHasSymbol("XPLMGetWeatherAtLocation") then ... end`.

#### 2.1.18 SYSTEM
A string telling you on witch computer system FlyWithLua (the simulator) is running. It's value is `"IBM"` on Windows systems, `"APL"` on Apple Macintosh systems and `"LIN"` on Linux systems.

#### 2.1.19 `SYSTEM_ARCHITECTURE`
Always `64` on FlyWithLua NG+ (both X-Plane 11 and X-Plane 12 are 64-bit only). Retained for backwards compatibility with older scripts that checked for 32-bit vs. 64-bit X-Plane 10.

#### 2.1.20 `XPLANE_LANGUAGE`
A string value showing the language of X-Plane's menus. The value can be `"English"`, `"French"`, `"German"`, `"Italian"`, `"Spanish"`, `"Korean"`, `"Russian"`, `"Greek"`, `"Japanese"`, `"Chinese"` or `"Unknown"`.

Since FlyWithLua version 2.0 all menu entries are no longer forced to English. To create a multiple language support for your plugin, write code like this *(All text other than English or German was translated using [Google Translator](http://translate.google.com/).)*:
<!-- vspace-ui: 8 -->
```lua
dataref("COM1", "sim/cockpit/radios/com1_freq_hz", "writable")

if XPLANE_LANGUAGE == "German" then
    add_macro("Stelle das Funkgert auf UNICOM", "COM1 = 12280")

elseif XPLANE_LANGUAGE == "French" then
   add_macro("Frquence radio point sur l'UNICOM", "COM1 = 12280")

elseif XPLANE_LANGUAGE == "Spanish" then
   add_macro("Punto de frecuencia de radio en la UNICOM", "COM1 = 12280")

elseif XPLANE_LANGUAGE == "Italian" then
   add_macro("Punto di frequenza radio sulla UNICOM", "COM1 = 12280")

else
   add_macro("Set radio to UNICOM", "COM1 = 12280")
end

```
<!-- vspace-ui: 8 -->
#### 2.1.21 `DIRECTORY_SEPARATOR`
A string containing the directory separator of the current OS.

#### 2.1.22 `SYSTEM_DIRECTORY`
The complete OS-specific path to the X-Plane root directory with trailing slash.

#### 2.1.23 `SCRIPT_DIRECTORY, ROOT_SCRIPT_DIRECTORY, CURRENT_SCRIPT_DIRECTORY, and SCRIPT_SUBDIRECTORY`
`SCRIPT_DIRECTORY` holds the complete OS-specific path to the script's directory, ending with a directory separator. For example, to write a file named `my_info.txt` into the script's folder (instead of X-Plane's main directory), use:

`infofile = io.open(SCRIPT_DIRECTORY .. "my_info.txt", "w")`

Starting with version 2.9.0 (1-level script subfolders inside `Scripts/`), three companion globals are also predefined:

- `ROOT_SCRIPT_DIRECTORY` -- Always points to the root `Resources/plugins/FlyWithLua/Scripts/` folder (with trailing separator).
- `CURRENT_SCRIPT_DIRECTORY` -- Always points to the directory containing the currently loading script (either `Scripts/` or `Scripts/<Subfolder>/`).
- `SCRIPT_SUBDIRECTORY` -- The 1-level subfolder name (e.g. `"MyAddon"`), or `""` for scripts directly in `Scripts/`.

When `SubfolderSetsScriptDirectory = 1` in `fwl_prefs.ini` (the default), `SCRIPT_DIRECTORY` is automatically scoped to `CURRENT_SCRIPT_DIRECTORY` while each subfolder script executes, so existing scripts that load local assets via `SCRIPT_DIRECTORY .. "asset.png"` work seamlessly inside subfolders. Helper sub-scripts loaded via `dofile()` from inside a script subfolder (such as `dofile(SCRIPT_DIRECTORY .. "sub_scripts/helper.lua")`) automatically inherit and lexically capture the same `SCRIPT_DIRECTORY`, `CURRENT_SCRIPT_DIRECTORY`, and `SCRIPT_SUBDIRECTORY` values, even inside callbacks executed after startup. When `SubfolderSetsScriptDirectory = 0`, `SCRIPT_DIRECTORY` always stays equal to `ROOT_SCRIPT_DIRECTORY`. See [Documentation/Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf](../Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf) for details.

#### 2.1.24 `INTERNALS_DIRECTORY`
The complete OS-specific path to the FlyWithLua Internals directory with trailing slash.

#### 2.1.25 `MODULES_DIRECTORY`
The complete OS-specific path to the FlyWithLua Modules directory with trailing slash.

#### 2.1.26 `AIRCRAFT_PATH`
The full path to your aircraft file, ending with a directory separator.

#### 2.1.27 `AIRCRAFT_FILENAME`
The name of the ACF aircraft file, including the extension "`.acf`".

#### 2.1.28 `DO_EVERY_FRAME_TIME_SEC`
The duration time in seconds of the every frame loop.

#### 2.1.29 `DO_EVERY_DRAW_TIME_SEC`
The duration time in seconds of the drawing loop.

#### 2.1.30 `DO_SOMETIMES_TIME_SEC`
The duration time in seconds of the loop to be executed sometimes.

#### 2.1.31 `DO_OFTEN_TIME_SEC`
The duration time in seconds of the often executed loop.

#### 2.1.32 `SCRIPTS_LOADING_TIME_SEC`
The time it takes to load all scripts.

#### 2.1.33 `CLOCKS_PER_SEC`
The number of clock ticks in one second, a C value depending on your system.

`1 / CLOCKS_PER_SEC` is the minimal time that can be measured.

#### 2.1.34 `LUA_MEMORY_USAGE_KB`
The memory usage of the Lua environment in kB. This is not the complete memory consumption of your scripts, as some objects like wave files are not stored into Lua, but are allocated in C by the plugin FlyWithLua.

<!-- pagebreak -->

### 2.2 Lua functions
The following functions are written in core C++ and are a part of the plugin. Most of them are multi-defined to handle different count of arguments.

#### 2.2.1 `DataRef( "variable name", "DataRef name" )`
1. *variable name* = Name of the Lua variable representing the DataRef.
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).

Binds a Lua variable to a DataRef *(You can spell it *dataref()* instead of *DataRef()*, if you don't like uppercase letters.)*. The connection will be forced to readonly. Not possible to array DataRefs.

#### 2.2.2 `DataRef( "variable name", "DataRef name", "readonly" )`
1. *variable name* = Name of the Lua variable representing the DataRef.
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *readonly* = Should the variable be pushed to X-Plane when it is changed? Say `"readonly"` to have it readonly or `"writable"` to make it writable.

Binds a Lua variable to a DataRef. The connection will be writealbe if you say `"writable"` as the third argument and if the DataRef is writable. Not possible to array DataRefs.

#### 2.2.3 `DataRef( "variable name", "DataRef name", "readonly", index )`
1. *variable name* = Name of the Lua variable representing the DataRef.
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *readonly* = Should the variable be pushed to X-Plane when it is changed? Say `"readonly"` to have it readonly or `"writable"` to make it writable.
4. *index* = The index of an array DataRef.

Binds a Lua variable to a DataRef. The connection will be writalbe if you say `"writable"` as the third argument and if the DataRef is writable. For array DataRefs use a fourth argument, the index starting at 0 (Zero). It will bind the element at the given index. It will not bind an array as a Lua table.

#### 2.2.4 `table = dataref_table( "DataRef name")`
1. *table* = Name of the Lua variable representing the DataRef. The variable will be a Lua table, access it like an anrray with index starting at 0 (Zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).

This function will create a table variable to access a DataRef. You can use it for any type of DataRef, no matter if the DataRef is an array or not. Here are some examples:
<!-- vspace-ui: 8 -->
```lua
-- the battery DataRef is an array of up to 8 battery switches
battery = dataref_table("sim/cockpit2/electrical/battery_on")

-- now we turn on the first battery of the plane
battery[0] = 1

-- but it will work on non-array DataRefs too
COM1FREQ = dataref_table("sim/cockpit/radios/com1_freq_hz")

-- switch it to UNICOM
COM1FREQ[0] = 12280
```
<!-- vspace-ui: 8 -->
#### 2.2.5 `define_shared_DataRef("DataRef name", "DataRef type")`
1. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
2. *DataRef type* = Type of the DataRef. This type is a string argument and can be `"Int"`, `"Float"`, `"IntArray"`, `"FloatArray"`, `"Double"` or `"Data"`.

With this function you will create a DataRef of the given type if it does not exist. If it exist and the type is different, you will get an error message. If it still exists with the same type, this command will do nothing. Shared DataRefs should help you interacting with other plugins.

#### 2.2.6 `table = create_dataref_table( "DataRef name", "DataRef type")`
1. *table* = Name of the Lua variable representing the DataRef. The variable will be a Lua table, access it like an anrray with index starting at 0 (Zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *DataRef type* = Type of the DataRef. This type is a string argument and can be `"Int"`, `"Float"`, `"IntArray"`, `"FloatArray"`, `"Double"` or `"Data"`.

Here you have the best way to create a new DataRef and connect it to a table variable inside Lua.

This is an example:
<!-- vspace-ui: 8 -->
```lua
-- A string must be created as a "Data" type
my_welcome_string = create_dataref_table("FlyWithLua/useless_samples/welcome", "Data")

-- no matter if it looks like a table, just index the first element to fill it
my_welcome_string[0] = "Hello World!"

-- another example, now we create an integer value
the_answer = create_dataref_table("FlyWithLua/useless_samples/the_answer", "Int")
the_answer[0] = 42

-- in times of alternative facts, we can have multiple answers
all_answers = create_dataref_table("FlyWithLua/useless_samples/answers", "IntArray")
all_answers[0] = 42
all_answers[1] = 2017
```
<!-- vspace-ui: 8 -->
#### 2.2.7 `DataRef name, Index, readonly, DataRef type, DataRef ID = get_DataRef_binding( "variable name" )`
1. *variable name* = Name of the Lua variable representing the DataRef.
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *Index* = The Index of the DataRef. This is always 0 (zero) if the DataRef isn't an array.
4. *readonly* = This results to `true` is the DataRef is readonly and `false` if it's writable.
5. *DataRef type* = Type of the DataRef. 1 = integer, 2 = float, 4 = double, 8 = float array, 16 = integer array and 32 = data (strings).
6. *DataRef ID* = The ID of the DataRef. A pointer to the memory, the DataRef is stored.

#### 2.2.8 `button( button number )`
1. *button number* = Number of the button, starting at 0 (zero).

Returns the value of the actual state of a joystick button. `button(i)` will result in `true` if the button is pressed, else it gives back `false`. The argument `i` must be an integer, ranging from 0 to 1599. Check out the number in X-Plane's advanced buttons menu.

#### 2.2.9 `last_button( button number )`
1. *button number* = Number of the button, starting at 0 (zero).

Returns the value of the state of a joystick button, as it was during the last frame. `last_button(i)` will result in `true` if the button was pressed, else it gives back `false`. The argument `i` must be an integer, ranging from 0 to 1599. Check out the number in X-Plane's advanced buttons menu.

> [!TIP]
> Always use `button()` and `last_button()` to grab joystick values instead of `DataRef("MyButton", "sim/joystick/joystick_button_values", "readonly", 123)` if you want fast code execution -- `button()` and `last_button()` deliver values much more efficiently than user-defined DataRefs.

#### 2.2.10 `create_switch( button number, DataRef name, index, off value, on value )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *off value* = Value to be set when button is not pressed (off).
5. *on value* = Value to be set when button is pressed (on).

This will turn a joystick button into a switch controlling a DataRef. If the button is not pressed, the DataRef will be set to the off value, else to the on value. The index is 0 (zero) for non-array DataRefs.

The last three arguments are optional. If you leave them away, Lua will guess 0 for the index and the off value and 1 for the on value. So this will be fine to let button no. 15 control the battery as a real hardware switch:

`create_switch(15, "sim/cockpit/electrical/battery_on")`

#### 2.2.11 `create_positive_edge_flip( button number, DataRef name, index, first value, second value )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *first value* = Value to be set when button is just pressed (positive edge detection).
5. *second value* = Value to be set when button is just pressed but the DataRef's value is equal to the first value.

This is similar to the `create_switch()` function, but it will flip between the two values, given as the last two arguments, every time a positive edge was detected (when the button is pressed just in that moment).

The last three arguments are optional. If you leave them away, Lua will guess 0 for the index and the first value and 1 for the second value. So this will be fine to let button no. 15 control the battery and flip it every time it is pressed:

`create_positive_edge_flip(15, "sim/cockpit/electrical/battery_on")`

Lua will automatically handle it like this:

`create_positive_edge_flip(15, "sim/cockpit/electrical/battery_on", 0, 0, 1)`

#### 2.2.12 `create_negative_edge_flip( button number, DataRef name, index, first value, second value )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *first value* = Value to be set when button is just released (negative edge detection).
5. *second value* = Value to be set when button is just released but the DataRef's value is equal to the first value.

Nearly the same as the function `create_positive_edge_flip()`, but it will react when the button is released. For an engineer, this is the negative edge of the button's signal.

#### 2.2.13 `create_positive_edge_trigger( button number, DataRef name, index, value )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *value* = Value to be set in the moment when button is pressed down (positive signal edge).

This will set the DataRef to the given value in the moment, when the button is pressed down, not during hold. In engineer's words it's a positive edge detection.

#### 2.2.14 `create_negative_edge_trigger( button number, DataRef name, index, value )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *value* = Value to be set in the moment when button is released (negative signal edge).

This will set the DataRef to the given value in the moment, when the button is released. In engineer's words it's a negative edge detection.

#### 2.2.15 `create_positive_edge_increment( button number, DataRef name, index, stepping, limit, rounding )`
1. *button number* = Number of the button, starting at 0 (zero).
2. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
3. *index* = The index of an array DataRef, else 0.
4. *stepping* = Value to be added to the DataRef when the button is pressed down (positive signal edge).
5. *limit* = Value that should not be trespass.
6. *rounding* = Value must be a power of ten, the DataRef should be rounded to.

This will increase the DataRef by the given step when the button is pressed down.

The parameter *rounding* is optional. If you give this value to Lua, the DataRef will be rounded.

Here is an example:

`create_positive_edge_increment(13, "sim/flightmodel/engine/ENGN_cowl", 2, 0.1, 1.0, 0.1)`

This will increase the cowl flap of engine no. 3 (X-Plane starts numbering at 0) by 0.1 up to the limit of 1.0 -- and the result will be rounded to one decimal place. Rounding is only possible to float DataRefs.

#### 2.2.16 `create_negative_edge_increment( button number, DataRef name, index, stepping, limit, rounding )`
The same as before, but with negative edge detection (works when the button is released).

#### 2.2.17 `create_positive_edge_decrement( button number, DataRef name, index, stepping, limit, rounding )`
Same as before, but decreases the DataRef.

An other example (the radio frequency is an integer DataRef):

```lua
create_positive_edge_increment(15, "sim/cockpit/radios/com1_freq_hz", 0, 100, 13797)
create_positive_edge_decrement(14, "sim/cockpit/radios/com1_freq_hz", 0, 100, 11800)
```

#### 2.2.18 `create_negative_edge_decrement( button number, DataRef name, index, stepping, limit, rounding )`
What the hell could this does? ;)

#### 2.2.19 `create_axis_median( axis number, variable name )`
1. *axis number* = Number of the axis, starting at 0 (zero).
2. *variable name* = Name of the variable to be filled with the median value of the axis.

Calculates a median value of the last five values from an axis and puts it into a Lua variable. This is an example how to store the median value of axis no. 3 (the fourth axis shown in X-Plane, as we start counting with zero) into the variable *median_throttle*:

`create_axis_median(3, "median_throttle")`

#### 2.2.20 `get( "DataRef name" )`
1. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).

Pulling a DataRef to Lua. This function returns one value pulled from the DataRef. Slower than the automatic pull, but does not need a variable. Good for initial scripts or macros. Highly not recommended in callbacks. This is the version used for non array DataRefs. If you try to pull an array DataRef with this function, you will get the first element of the array.

An easy way of reading out a DataRef interactively in the Developer Console (`Plugins > FlyWithLua > Developer Console`):

`print(get("sim/aircraft/weight/acf_m_fuel_tot"))`

#### 2.2.21 `get( "DataRef name", index )`
1. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
2. *index* = The index of an array DataRef.

Pulling a DataRef to Lua. This function returns one value pulled from the DataRef. Slower than the automatic pull, but does not need a variable. Good for initial scripts or macros. Highly not recommended in callbacks. This is the version used for array DataRefs.

#### 2.2.22 `set( "DataRef name", value )`
1. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
2. *value* = The value you want to push to the DataRef.

Pushing a given value to a DataRef. Not possible for array or string DataRefs. The set function is slower than the automatic pushing of variables to DataRefs. But on the other hand it will not create a global variable. This can provide getting in confict between multiple scripts using the same variable for different DataRefs, a situation normally crashing the system.

Use the set function to fill DataRefs during startup (typically config files) or in macros, when you only need to push the values (and do not need to pull them into Lua variables).

#### 2.2.23 `set_array( "DataRef name", index, value )`
1. *DataRef name* = Name of the DataRef. Look at the local `Resources/plugins/DataRefs.txt` or [X-Plane DataRefs](https://developer.x-plane.com/datarefs/).
2. *index* = The index of an array DataRef.
3. *value* = The value you want to push to the DataRef.

Does the same as the `set()` function, but to be used for array DataRefs.

> [!WARNING]
> **Active Joystick Profile Override (Sections 2.2.24-2.2.27):** `set_button_assignment()`, `set_axis_assignment()`, `clear_all_axis_assignments()`, and `clear_all_button_assignments()` programmatically overwrite X-Plane's active Joystick Profile in memory. Never call them from scripts you intend to share with other users -- for per-aircraft hardware setups, most pilots should use X-Plane's built-in Joystick Profiles instead.

#### 2.2.24 `set_button_assignment( button number, "simulator function")`
1. *button number* = Number of the button (starting with 0).
2. *simulator function* = Name of the function you want to assign. You can copy&paste the name from X-Plane's advanced button setting menu. Must be a string, don't forget the brackets.

Assigning a function given by X-Plane to a joystick button. The same as clicking it inside the advanced button settings menu. Usefull to make different configs for different planes or situations.

#### 2.2.25 `set_axis_assignment( axis number, "axis function", "reverse")`
1. *axis number* = Number of the axis (starting with 0). Since X-Plane 10.10 Austin forces you to guess the numbers or to view inside the config files. Counting them inside the menu is no longer possible. Please ask him why he did it, not me.
2. *axis function* = Name of the function you want to assign. You can copy&paste the name from X-Plane's advanced button setting menu. Must be a string, don't forget the brackets.
3. *reverse* = a string telling X-Plane to reverse the axis if the value is `"reverse"` or to set a normal axis if the value is `"normal"`.

Assigning axis functions. Possible values for the function names are: `"none"`, `"pitch"`, `"roll"`, `"yaw"`, `"throttle"`, `"collective"`, `"left toe brake"`, `"right toe brake"`, `"prop"`, `"mixture"`, `"carb heat"`, `"flaps"`, `"thrust vector"`, `"wing sweep"`, `"speedbrakes"`, `"displacement"`, `"reverse"`, `"elev trim"`, `"ailn trim"`, `"rudd trim"`, `"throttle 1"`, `"throttle 2"`, `"throttle 3"`, `"throttle 4"`, `"prop 1"`, `"prop 2"`, `"prop 3"`, `"prop 4"`, `"mixture 1"`, `"mixture 2"`, `"mixture 3"`, `"mixture 4"`, `"reverse 1"`, `"reverse 2"`, `"reverse 3"`, `"reverse 4"`, `"landing gear"`, `"nosewheel tiller"`, `"backup throttle"`, `"cowl flaps"`, `"view left/right"`, `"view up/down"`, `"view zoom"`, `"camera left/right"`, `"camera up/down"`, `"camera zoom"`, `"gun/bomb left/right"`, `"gun/bomb up/down"`, `"VR Touchpad X"`, `"VR Touchpad Y"` and `"VR Trigger"`.

#### 2.2.26 `clear_all_axis_assignments()`
Sets all assignments to `"none"`.

#### 2.2.27 `clear_all_button_assignments()`
Sets all assignments to `"sim/none/none"`.

#### 2.2.28 `set_pilots_head( x, y, z, heading, pitch )`
1. *x*, *y*, *z* = Position of pilot's head relative to the plane.
2. *heading* = The heading of pilot's head.
3. *pitch* = The pitch of pilot's head.

This will set the pilot's head in position and angle. If we are not in 3D view, 3D view will be set.

#### 2.2.29 `x, y, z, heading, pitch = get_pilots_head( )`
1. *x*, *y*, *z* = Position of pilot's head relative to the plane.
2. *heading* = The heading of pilot's head.
3. *pitch* = The pitch of pilot's head.

This will get the pilot's head position and angle.

#### 2.2.30 `command_begin( "simulator function" )`
1. *simulator function* = Name of the function you want to assign. You can copy&paste the name from X-Plane's advanced button setting menu.

Execute a simulator given command only one time.

This will execute the "*begin*" part of a command. X-Plane's commands have three phases. What really will happen when you execute one of this parts depends on the original programming made by Laminar Research  (or other). In some cases you will have to experiment the right command call (the right phase).

#### 2.2.31 `command_once( "simulator function" )`
1. *simulator function* = Name of the function you want to assign. You can copy&paste the name from X-Plane's advanced button setting menu.

Execute a simulator given command only one time.

This will execute the "*main*" part of a command. X-Plane's commands have three phases. What really will happen when you execute one of this parts depends on the original programming made by Laminar Research  (or other). In some cases you will have to experiment the right command call (the right phase).

In nearly 100% this is the phase you want to call.

#### 2.2.32 `command_end( "simulator function" )`
1. *simulator function* = Name of the function you want to assign. You can copy&paste the name from X-Plane's advanced button setting menu.

Execute a simulator given command only one time.

This will execute the "*end*" part of a command. X-Plane's commands have three phases. What really will happen when you execute one of this parts depends on the original programming made by Laminar Research  (or other). In some cases you will have to experiment the right command call (the right phase).

#### 2.2.33 `logMsg( "string" )`
1. *string* = What you want to say.

Write a string into the `Log.txt` file in X-Plane's main directory and the FlyWithLua Developer Console.

#### 2.2.34 `XPLMSpeakString( "string" )`
1. *string* = What you want to say.

Speaks the string if text-to-speak is enabled. This function will return immediately, the string will be spoken asynchronously. If you fire up multiple strings at once, you will get a confusing mix. So take care of timing. The text will be in the dev console, Log.txt file and it the ATC window if it is open.

#### 2.2.35 `print( ... )`
Prints one or more tab-separated values to both the Developer Console and X-Plane's `Log.txt` file.

#### 2.2.36 `console_print( ... [, opts] )` *(v2.9.0+)*
Prints one or more tab-separated values directly to the FlyWithLua Developer Console's **Console I/O** stream (so it is never hidden by the `Info` filter checkbox and does not spam X-Plane's `Log.txt` unless requested).

You can optionally pass a trailing options table `{ log = true, open = true, level = "warning", styled = true }` (aliases `log_to_file`, `auto_open` / `auto_open_console`, `severity`, `rich`):
- `log = true` -- Also mirrors the message to X-Plane's `Log.txt` (default `false`; strips XML tags when `styled = true`).
- `open = true` -- Automatically opens (or brings to front) the Developer Console window (default `false`).
- `level` -- Console severity tag: `"console"` (default, Console I/O), `"info"`, `"warning"` (or `"warn"`), or `"error"` (or `"err"`).
- `styled = true` -- Renders ImGee inline StyledText XML tags (`<b>`, `<i>`, `<code>`, `<key>`, `<pill color=#2563eb>`, `<badge>`, `<color=green>`, vector icons) inside the Developer Console while automatically stripping tags to plain text for Search, Copy, and `Log.txt` (default `false`).

```lua
console_print("Button 320 pressed")
console_print("Status:", "OK", { open = true })
console_print("Low fuel warning!", { level = "warning", log = true, open = true })
console_print("Key <b>VKEY=</b><code>82</code> <key>R</key> + <pill color=#16a34a>SHIFT</pill>", { styled = true })
```

#### 2.2.37 `open_console_window()` / `close_console_window()` / `is_console_window_open()` *(v2.9.0+)*
Programmatically opens (or brings to front), closes, or queries the visibility of the native FlyWithLua **Developer Console** window, obeying all of the user's saved window preferences (theme, zoom, glass/opacity, and 2D/VR placement). Built-in diagnostic tools such as `Show joystick button numbers` and `Show keystroke numbers` use `open_console_window()` and `console_print()` so their output works cleanly in both 2D and VR.

#### 2.2.38 `do_sometimes( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every 10 sec.

Calculates a string of Lua code from time to time.

#### 2.2.39 `do_often( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every sec.

Calculates a string of Lua code very often.

#### 2.2.40 `do_every_frame( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every single frame.

Calculates a string of Lua code every single frame. Can slow down the simulator at a glance. Use this function carefully!

#### 2.2.41 `do_every_frame_before( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every single frame before flight loop.

Calculates a string of Lua code every single frame before flight loop. Can slow down the simulator at a glance. Use this function carefully!

#### 2.2.42 `do_every_frame_after( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every single frame after flight loop.

Calculates a string of Lua code every single frame after flight loop. Can slow down the simulator at a glance. Use this function carefully!

> [!WARNING]
> **Legacy 2D Drawing, Bubbles & Global Input Functions Moved to Appendix A**<br/>
> The pre-XP11 2D screen-overlay and global input hooks (`do_every_draw()`, `do_on_keystroke()`, `do_on_mouse_wheel()`, `do_on_mouse_click()`, `draw_string*()`, `measure_string()`, and `*bubble()`) have been moved to **Appendix A** to keep this reference focused on modern APIs. Raw OpenGL drawing (`draw_string*()`, `glBegin_*()`) and global input sniffers **do not work in VR or popped-out windows** and should not be used in new scripts. *(Note: existing `bubble()`, `big_bubble()`, and `huge_bubble()` calls are automatically modernized in v2.9.0 onto FlyWithLua's Panel-Graphics-safe ImGee 2D overlay with optional `{ styled = true, accent = ... }` styling -- see Appendix A.2.11.)*<br/>
> **Use instead:** Build VR-ready interactive windows with **LuiGee (`create_luigee_window()`)** or native ImGui (**Chapter 4**), and expose user-bindable actions with **`create_command()`** (Section 2.2.47).

#### 2.2.43 `do_on_exit( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be executed when Lua stops. This will be executed only on normal stops, like changing the airport or aircraft or shutting down X-Plane. The code can/will not be executed on errors.

Use this function to collect code that is executed when Lua stops working because of a script reload. This is not for error handling, but can be useful if you want to store values to disk for the next time you start Lua.

#### 2.2.44 `add_macro( "macro name", "Lua code string" )`
1. *macro name* = Name of the macro. This string is used for the menu entry.
2. *Lua code string* = A string containing Lua code you want to be calculated when the user clicks on the menu entry.

Make a menu entry to calculate a little piece of Lua code on demand.

#### 2.2.45 `add_ATC_macro( "macro name", "Lua code string" )`
1. *macro name* = Name of the macro. This string is used for the menu entry.
2. *Lua code string* = A string containing Lua code you want to be calculated when the user clicks on the menu entry.

Make a menu entry to calculate a little piece of Lua code on demand. Menu entry will be created inside the ATC menu, instead of the macro menu. Nice to collect some radio settings for recurrent situations like flying home to your base airport. Can save a lot of clicks.

#### 2.2.46 `add_macro( "macro name", "activation code string", "deactivation code string", "default state" )`
1. *macro name* = Name of the macro. This string is used for the menu entry.
2. *activation code string* = A string containing Lua code you want to be calculated when the user turns on the menu item.
3. *deactivation code string* = A string containing Lua code you want to be calculated when the user turns off the menu item.
4. *default state* = A string either `"activate"` or `"deactivate"` to define the default state of the menu entry.

Creating a menu entry with a switch. Only possible for macro menu, not for the ATC menu. See the tutorial above for an example (auto setting the transponder).

#### 2.2.47 `create_command( "command name", "command description", "begin code string", "continue code string", "end code string" )`
1. *command name* = Name of the command, as X-Plane wants it to be (slash separated).
2. *command description* = A string describing your command. Can be found in X-Plane's keyboard and joystick menu.
3. *begin code string* = A string containing Lua code you want to be calculated when the command begins.
4. *continue code string* = A string containing Lua code you want to be calculated when the command continues (one per frame).
5. *end code string* = A string containing Lua code you want to be calculated when the command ends.

Creates a custom X-Plane command that users can bind directly in X-Plane's Keyboard and Joystick settings -- the recommended, zero-polling way to expose script actions without using legacy global keystroke hooks.

If you want to distribute a custom command script to other users, prefer local `dataref_table()` or `XPLMFindDataRef()` / `XPLMGetData*()` calls rather than global `DataRef()` variable bindings, so your script will never collide with another script that binds the same writable DataRef under a different global variable name.

> [!WARNING]
> Never use a custom command name starting with `"sim/..."`, or Austin will kill you.

There is a demo script "`test command.lua`" in `Scripts (disabled)/`, showing how to use this powerful feature.

#### 2.2.48 `table = directory_to_table( "path" )`
1. *table* = A variable you want to be filled with a Lua table containing all filenames inside the given directory.
2. *path* = A string with the path of the directory. The path can be written in Unix style, independent from the OS FlyWithLua is running on.

Will return a simple table containing all filenames in alphabetical order. Only the filenames are returned, without the path.

#### 2.2.49 `place_aircraft_at( "ICAO" )`
1. *ICAO* = A string with the ICAO code of the airport you want to place the user to.

Lua will be stopped for a moment and the plane will be replaced. This can take some time, so please be patient. Please remember that all Lua scripts will be reloaded after this action!

#### 2.2.50 `load_aircraft( "path and full filename" )`
1. *path and full filename* = A string with the path of your file. The path can be written in Unix style, independent from the OS FlyWithLua is running on. You will need the full filename including the ending.

Lua will be stopped for a moment and the plane will be changed. This can take some time, so please be patient. Please remember that all Lua scripts will be reloaded after this action!

This is an example:
<!-- vspace-ui: 8 -->
```lua
load_aircraft("Aircraft/General Aviation/Cessna 172SP/Cessna_172SP.acf")
```
<!-- vspace-ui: 8 -->
#### 2.2.51 `load_situation( "path and full filename" )`
1. *path and full filename* = A string with the path of your file. The path can be written in Unix style, independent from the OS FlyWithLua is running on. You will need the full filename including the ending.

Lua will be stopped for a moment and the situation file will be loaded. This can take some time, so please be patient. Please remember that all Lua scripts will be reloaded after this action!

This does the same as the menu item `File > Load Situation`.

#### 2.2.52 `save_situation( "path and full filename" )`
1. *path and full filename* = A string with the path of your file. The path can be written in Unix style, independent from the OS FlyWithLua is running on. You will need the full filename including the ending.

The current situation is written into a file. You will have to use the ending `.sit` for situation files, to make sure that you can load them with X-Plane's menu.

This does the same as the menu item `File > Save Situation`.

#### 2.2.53 `reload_scenery()`
This will reload the scenery silently. But keep in mind that reloading the scenery will freeze the simulation for a moment, depending on the complexity of your scenery and the power of your CPU.

Reloading the scenery with this function call will not reload the scripts.

#### 2.2.54 `crash_the_sim()`
Believe me, you will never ever want to know what this function does to your simulator.

#### 2.2.55 `run_script( "path" [, force_or_opts] )` *(v2.9.0+)*
Safely loads and executes a FlyWithLua script file **at most once per Lua VM session**, sharing the same canonical loaded-script registry used when FlyWithLua auto-loads `Scripts/` (and 1-level addon subfolders) at startup or on **Reload Scripts**.

This is the recommended way to run standalone or disabled scripts interactively (and is what the Developer Console's **Run File** picker calls) instead of raw `dofile()`, which always re-executes top-level code and can duplicate callbacks or side effects.

1. *path* = Either a full filesystem path, a path relative to `PLUGIN_MAIN_DIRECTORY` (for example `"Scripts (disabled)/LuiGee_Font_Demo.lua"`), or a path relative to `SCRIPT_DIRECTORY`.
2. *force_or_opts* *(optional)* = Either a boolean (`true` forces re-running an already-loaded script) or an options table:
   - `force = false` -- Set `true` to re-run even if this script was already loaded in the current session.
   - `report = true` -- Reports newly registered macros and commands in the Developer Console (and recalls them if the script was already loaded).
   - `quiet = false` -- Set `true` to suppress Developer Console output while keeping normal `Log.txt` logging.
   - `log = true` -- Writes `FlyWithLua Info: run_script() ...` entries to X-Plane's `Log.txt` (default `true`).

Returns `true` if the script ran cleanly, or `false, reason` (`"already loaded"`, `"file not found"`, or the Lua error string). Even when `force = true` or raw `dofile()` is used, `add_macro()`, `add_ATC_macro()`, and `create_command()` update matching names in place to avoid duplicate menu items or double-fired command callbacks.

```lua
-- Run a demo script once per session (relative to FlyWithLua/)
local ok, err = run_script("Scripts (disabled)/LuiGee_Font_Demo.lua")

-- Force a re-run if you intentionally closed a one-shot demo window
run_script("Scripts (disabled)/Fmod_Demo.lua", true)

-- Run quietly from another script while still logging to Log.txt
run_script("Scripts (disabled)/QNH_helper.lua", { quiet = true })
```

<!-- pagebreak -->

## 3. Modules
You can write a module file to create new functions, predefined DataRefs, global variables or whatever you need for more than one script file. The file must be named *name you want*`.lua` and must be copied into this folder:

`"/path/to/X-Plane 12/Resources/plugins/FlyWithLua/Modules/"`

For the more advanced Lua coders, the Lua engine searches `Internals/` (`?.lua`) first and then `Modules/` using the search pattern:

`"?.lua;?/init.lua;?/?.lua"`

That third pattern (`?/?.lua`) lets third-party libraries live cleanly inside their own `Modules/<LibraryName>/<LibraryName>.lua` subfolder (alongside helper files or updater manifests) and still be loaded with `require("LibraryName")`.

If you do not understand it, don't matter. This will be a quick and ugly info:

Create a file with an ending `.lua` and start with a first line exactly as shown:
<!-- vspace-ui: 8 -->
```lua
module(..., package.seeall);

-- here comes your own code
function say_hello()
  print("Hello World!")
end
```
<!-- vspace-ui: 8 -->
When the first line is spelled 100% correct, you can get access to the module from every script inside the `Scripts` folder. Just start with the name of the module followed by "`.`" (a dot) followed by what you want to access. If you named the file shown above "`nonsense.lua`", then you can write a script like this.
<!-- vspace-ui: 8 -->
```lua
require("nonsense")

-- let's say hello
nonsense.say_hello()
```
<!-- vspace-ui: 8 -->
In all files you want access to your module, you have to start the script with a Lua command `require()`, to tell Lua which module you want to use. If you want access to more than one module, use multiple `require()` commands.

### 3.1 The Radio Module
If you start your script with a line like this:

`require("radio")`

you will get all major DataRefs writable to access to the radios. They are:

`COM1`, `COM2`, `COM1_STDBY`, `COM2_STDBY`, `NAV1`, `NAV2`, `NAV1_STDBY`, `NAV2_STDBY`, `ADF1`, `ADF2`, `ADF1_STDBY`, `ADF2_STDBY`, `DME`, `DME_STDBY`, `OBS1`, `OBS2`, `SQUAWK` (0000 to 7777), `TRANSPONDER_MODE` (0=off, 1=standby, 2=on, 3=test), and `HDG`.

---

### 3.2 The Bit Module
The Bit module is included as a part of the LuaJIT system. A documentation to bitwise operations provided by these module can be found here:

[http://bitop.luajit.org/](http://bitop.luajit.org/)

To use the Bit module, simply start your script with:

`require("bit")`

---

### 3.3 Bundled Modules vs. `Internals/`
FlyWithLua ships Lua libraries across two folders:
- **`Internals/`:** Core plugin bootstrap scripts (`FlyWithLua.ini`, `FlyWithLua.exit`, `EnterLineOfCode.lua`, `bubbles.lua`, etc.) plus opt-in built-in libraries (`radio.lua`, `graphics.lua`, `arcaze.lua`, `md5.lua`).
- **`Modules/`:** General-purpose libraries (`socket`, `mime`, `ltn12`, `LuaXml`, `lfs_ffi`, `SMA_smoother`) plus three **legacy 2D OpenGL drawing modules** retained for backwards compatibility with older scripts: `HUD.lua`, `instrument.lua`, and third-party `jjjLib1.lua` (by `3j`, used by classic scripts such as `3jFPS-wizard`). None of those three use ImGui -- for new interactive windows and panels, see Chapter 4 (`ImGui & LuiGee Windows`).

<!-- pagebreak -->

![A modern FlyWithLua / LuiGee window in action: zoomable rich Markdown, vector icons, callouts, floated figures, Glass backdrop, and theme controls](<../images/imgee/fig_doc_viewer.png =460 center>)

## 4. ImGui & LuiGee Windows

FlyWithLua lets you build interactive user interfaces directly inside X-Plane -- but to make sense of the APIs available today, it helps to understand a bit of history.

Originally, X-Plane plugins drew text and graphics directly onto the 2D screen with OpenGL (for example, calling `XPLMDrawString()` or FlyWithLua's `do_every_draw()` and `graphics.lua` helpers) -- anywhere on the screen, inside a window or not. FlyWithLua still supports those legacy 2D screen-drawing APIs so older scripts keep working (see **Appendices A-C**), **but we strongly recommend against using them for new scripts.**

In X-Plane 11 (SDK 3.0), Laminar Research modernized the simulator's **floating window** system -- adding UI-scale-aware boxel geometry, layered focus, and built-in window management -- and FlyWithLua exposes that modern framework natively. New scripts should draw strictly *inside* floating windows rather than directly onto the screen. Floating windows give users a clean, organized container: they can be focused on top of other windows (capturing keyboard input predictably), dragged wherever the user wants (with all contents positioned relative to the window, and optionally resizable if you enable it), **popped out into native OS windows** (for example, onto a second monitor), and **positioned in 3D inside the cockpit in VR**. All of those capabilities come automatically with every floating window.

Once you decide to use a floating window, the next choice is *which graphics API* your script uses to draw the user interface inside it:

1. **Legacy -- Plain OpenGL floating windows (`float_wnd_create(..., false)`):** Retained only for older scripts built directly on OpenGL / `graphics.lua`, with no long-term platform guarantees (see **Appendix D**). We recommend migrating away from these for any active project.
2. **Modern -- ImGui floating windows (`create_luigee_window()` or `float_wnd_create(..., true)`):** Powered by [Dear ImGui](https://github.com/ocornut/imgui) (`1.92.8`), letting you build your entire UI in the **immediate-mode** style. On X-Plane 12.4.4+, FlyWithLua automatically renders ImGui windows via X-Plane's modern **Panel Graphics** backend while keeping seamless OpenGL fallback on X-Plane 11 and earlier X-Plane 12 builds.

From here on, **Chapter 4 assumes you are building modern ImGui-based floating windows.** See **Appendix D** for legacy floating windows (and **Appendices A-C** for legacy 2D screen drawing).

Each ImGui window runs in its own ImGui context where you can draw controls, text, and custom graphics, while sharing a common set of bundled scalable TrueType fonts (`Roboto-*`, `RobotoMono-Regular`) and any drop-in `.ttf`/`.otf` fonts you install in `Custom_Fonts/` (covered in **Section 4.3** and the [Dear ImGui Font Guide](../Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf)).

While raw ImGui gives you everything you need to build a window from scratch, doing it purely by hand still leaves a lot on your plate -- scaling fonts cleanly, loading images, managing window chrome, zoom, color themes, transparency, VR ergonomics, and saving window geometry and user preferences. For that reason, **FlyWithLua NG+** introduces **LuiGee** (built on the ImGee C++ toolkit): a high-level layer right inside ImGui that handles managed windows and cockpit controls out of the box so you don't have to reinvent all of that plumbing yourself.

> [!TIP]
> **Choosing Your ImGui Entry Point:** Think of **LuiGee** as FlyWithLua's **"window manager"** for ImGui-based windows. While ImGui itself gives you a large set of basic UI widgets, LuiGee builds on top of it with managed windows and high-level cockpit controls so you can build clean, VR-ready interfaces with a fraction of the code.

| Tier | API / Entry Point | Best For |
| :--- | :--- | :--- |
| **1. Managed LuiGee Window (Recommended)** | `create_luigee_window()` / `imgui.DocWindow` | Turnkey ImGui windows with built-in Zoom, 5 Themes, Glass/Saturation, VR support, `[Fit]`, saved prefs, Markdown, and cockpit widgets (**Section 4.1-4.2** & the [LuiGee UX Guide](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf)). |
| **2. Native ImGui Window (DIY)** | `float_wnd_create(..., true)` + `imgui.*` | Custom ImGui windows when you want to configure and manage window chrome, layout, and state yourself (**Section 4.4** below). |
| **3. Plain Floating Window / Legacy 2D OpenGL** | `float_wnd_create(..., false)`, `do_every_draw()`, `glBegin_*`, `graphics.lua`, `HUD.lua`, `jjjLib1.lua` | Maintaining classic 2D screen overlays and older scripts (**Appendices A-D**). Retained for backwards compatibility -- not recommended for new interactive UIs. |

### 4.1 LuiGee Managed Windows and Extended Widgets
**LuiGee** (a play on *Lua* + *ImGee*, FlyWithLua's underlying C++ ImGui toolkit) turns creating a polished X-Plane window from hundreds of lines of boilerplate into a single declarative Lua call: `create_luigee_window(...)`.

![LuiGee "panel" window chrome (shown in the Rusty theme; defaults to Charcoal): top drag bar with close and pop-out buttons, inline zoom / Fit / theme / Glass / cursor controls, and inset content frame](<../images/imgee/themes/rusty/fig_chrome_panel.png =470 center>)

Before looking at code, here is what every managed LuiGee window gives both you and your users out of the box -- all configurable, and all with sensible defaults:

- **Draggable, resizable, Pop-Out, and VR-ready by default:** Every LuiGee window ships with a monospace top title bar containing built-in `[X]` close and `[Pop-Out / Pop-In]` buttons.
  - **Dragging & resizing:** Drag anywhere along the title bar to move the window, or *right*-drag from anywhere in the window to move it. Windows are **resizable by default** (`resizable = true`); setting `resizable = false` locks a fixed layout size while still allowing zoom to scale the window proportionally.
  - **Switching window modes (2D, Pop-Out, VR):** Moving a window between an in-simulator 2D window, a popped-out OS window (such as on a second monitor), and a 3D VR window is seamless -- your zoom setting (font and UI scale) carries across every switch, and if you adjust the zoom while popped out, popping back into X-Plane scales the restored window to match instead of snapping back to an outdated 100% size.
  - **Position retention:** Window positions are remembered separately between in-simulator 2D and popped-out OS mode, so moving a popped-out window onto a second monitor won't disturb where it reappears when you pop it back in *(nudged only if a larger zoom needs room to stay on screen; whenever you switch into VR or open a window in VR mode, X-Plane places it directly in front of your headset to start)*.
![Compact "widget" chrome with its gear configurator popover open (Zoom, Fit, Theme, Glass, Tint, Dynamic Cursors)](<../images/imgee/fig_chrome_widget_open.png =205 float-right>)

- **Two window chrome styles (`"panel"` and `"widget"`):** "Chrome" is the built-in frame, drag bar, and control strip around your content. LuiGee keeps the chrome at a constant, crisp size while only your window's inner content scales when the user zooms -- so header controls stay compact and predictable at every zoom level.
  - **`"panel"` (default):** A full top drag bar plus an inline control strip containing zoom, `[Fit]`, theme, Glass/Opacity/Saturation, and dynamic-cursor controls (shown above). By default, LuiGee locks the panel's minimum width to fit the full control strip so zooming down or resizing never hides the zoom slider (`MinWidthLock`); authors who want a narrower panel can opt into `adaptive_collapse = true` so the strip folds into a compact gear popover when narrowed.
  - **`"widget"`:** A tight, compact single-bar layout with the appearance controls tucked inside a top-left gear popover and zero extra toolbar height -- ideal for small instruments, mixers, and checklist strips.

<br clear="all"/>

- **Built-in zoom with proportional window scaling:** Users can scale text and controls inside the window (default range `75%`-`200%`, configurable) by clicking `-` or `+`, dragging or clicking directly on the zoom slider, rolling the mouse wheel over the slider (or using a thumbstick in VR), or clicking the reset button to toggle back to `100%` (with 1-click undo). Because the chrome stays fixed while your inner content scales, LuiGee automatically resizes the outer window proportionally as zoom changes (`scale_on_zoom = true`, strongly recommended) so your layout stays intact without cramped scrollbars -- though you can opt out with `scale_on_zoom = false`. If the user manually resizes the window, the `[Fit]` button snaps it cleanly back to the scaled baseline (also with 1-click undo).

![Built-in zoom: 100% default vs. 135% scaled body content while the header chrome stays crisp at 1.0x](<../images/imgee/fig_chrome_zoom_and_fit.png =470 center>)

- **Glass mode, Opacity, Saturation, and Themes:** **Glass** mode (enabled by default in-sim) gives your window a translucent HUD-style backdrop over X-Plane's 3D view with an **Opacity** slider (`10%`-`100%`). Turning Glass off -- or popping the window out into a native OS window, where X-Plane disables transparency while remembering your in-sim Glass preference -- switches to a solid opaque backdrop with a **Saturation** slider (labeled **Tint** inside the compact gear popover) to dial theme color intensity from neutral gray to full palette tint. Users can switch live among **5 built-in themes**: `Charcoal` *(default)*, `Rusty`, `Dark`, `Classic`, and `Paper Light`.

![Glass ON (translucent backdrop at 75% Opacity) vs. Opaque (solid neutral + 60% theme tint) in Charcoal and Paper Light](<../images/imgee/fig_chrome_glass_vs_opaque.png =470 center>)

![All 5 built-in LuiGee / ImGee color themes: Charcoal (default), Rusty, Dark, Classic, and Paper Light](<../images/imgee/fig_theme_swatches_grid.png =470 center>)

- **Automatic preference persistence, commands, and macros:** Every window automatically saves and restores its geometry, zoom, theme, glass/opacity/saturation, cursor setting, and your script's own custom settings (`wnd:get_pref` / `wnd:set_pref`) in `Output/preferences/FlyWithLua/<id>_prefs.ini`. Passing `command` and `macro` fields in the options table wires up a keyboard/joystick toggle command and a FlyWithLua Macros menu entry automatically.
- **Extended widgets, active cursors, and Markdown:** Inside your window, LuiGee also adds Markdown rendering (`imgui.MD`), hover-delayed `imgui.TimedTooltip` cards, animated toggle switches, rotary knobs, mouse-wheel sliders/combos with 1-click reset/undo, dynamic mouse cursor affordances (`Hand`, `ResizeEW`, `ResizeNS`), and 3-line in-sim manual viewers (`imgui.DocWindow`).

Because all of the above comes with defaults (`chrome = "panel"`, `resizable = true`, `theme = "Charcoal"`, `glass = true`, `opacity = 0.95`, `scale_on_zoom = true`, `persist = true`), a minimal working window only needs a few lines of Lua:

> [!TIP]
> **Try it live right now:** If you are reading this inside X-Plane's Reference Manual, click **Copy** on the block below, open `Plugins > FlyWithLua > Developer Console`, paste into `lua>` (which switches **Multi** ON automatically), and press **Run** (`Ctrl+Enter`) to see the window appear immediately!

```lua
local my_wnd = create_luigee_window({
    id       = "my_tool",         -- saves prefs to my_tool_prefs.ini
    title    = "My Tool",         -- shown in the drag bar and OS title bar
    width    = 460,               -- baseline 1.0x width in boxels
    height   = 300,               -- baseline 1.0x height in boxels
    -- Defaults used here: chrome = "panel", resizable = true,
    -- theme = "Charcoal", glass = true, scale_on_zoom = true, persist = true
    on_build = function(wnd)
        imgui.TextUnformatted("Hello from a managed LuiGee window!")
        if imgui.Button("Toggle Landing Lights") then
            command_once("sim/lights/landing_lights_toggle")
        end
    end,
})
```

#### 4.1.1 LuiGee Flight-Deck UX Controls (In a Nutshell)
Managed window chrome is only the starting point. Stock ImGui widgets (plain drag-only sliders, instant-pop tooltips, static arrow cursors) can feel stiff in a flight simulator, so LuiGee includes a full suite of cockpit-grade controls on top of standard `imgui.*`. Because that widget library continues to evolve, the complete function-by-function enumeration lives in the dedicated [LuiGee UX Guide](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf) *(clicking that link inside X-Plane opens the interactive LuiGee UX Guide window directly, with 1-click Copy buttons on every recipe)*. In a nutshell, LuiGee gives scripts:

- **Mouse-wheel "chasers" & resettable controls:** Attach smooth scroll-wheel stepping (plus 1-click reset/undo and automatic VR wand gliding) to sliders, combos, and dials (`imgui.MouseWheelSliderFloat`, `imgui.MouseWheelSliderInt`, `imgui.MouseWheelCombo`, `imgui.PercentSliderWithReset`, `imgui.SelectPulldown`, rotary `imgui.Knob`).
- **Hover-delayed tooltips (`imgui.TimedTooltip`):** Calm, anti-distraction delayed tooltip cards (plain text or rich Markdown) instead of jarring instant-pop stock tooltips.
- **Active cursor affordances (`Hand`, `ResizeEW`, `ResizeNS`):** Controls signal clickability and scrollability (`imgui.ButtonLink`, `imgui.CheckboxLink`, `imgui.TextLink`), with an opt-out toggle in window chrome.
- **Tactile switches, FontAwesome & vector icons, and file dialogs:** Animated `imgui.ToggleButton` switches, all **996 FontAwesome 5 Solid icons** automatically merged into every font (`imgui.FA.PLANE`, `imgui.FA.COG`, `imgui.fa("plane-departure")`) alongside resolution-independent vector icons (`imgui.Icon`, `imgui.IconButton`, `imgui.ButtonIcon`), `imgui.CopyButton` / `imgui.CopyLastItemButton`, and modal `imgui.OpenFileDialog` / `imgui.SaveFileDialog` (with custom confirm button labels and Finder-style **`/`** or clickable **`Path:`** Go-to-Path).
- **In-sim documentation windows (`imgui.DocWindow` / `imgui.DocumentViewer`):** Embed searchable, zoomable Markdown manuals with a TOC sidebar and companion PDF support in a few lines of Lua.

For the full options table, handle methods (`wnd:show()`, `wnd:get_pref()`, etc.), `"widget"` examples, and every extended widget API, click [FlyWithLua_LuiGee_UX_Guide.pdf](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf) or open `Plugins > FlyWithLua > LuiGee UX Guide`.

### 4.2 Building Immediate-Mode UIs, Styled Text & Markdown
Whether you create a managed **LuiGee window** (`create_luigee_window({ on_build = ... })`) or a bare **DIY ImGui window** (`float_wnd_create(..., true)` + `float_wnd_set_imgui_builder(...)`), you build the contents inside your builder callback the exact same way using **immediate-mode ImGui**:

- **Your Lua variables hold the state:** ImGui widgets do not store checkbox/slider/text values inside widget objects. Keep your state in ordinary Lua `local` variables (or DataRefs), pass the current value into each `imgui.*` widget every frame, and update your variable whenever the widget returns `changed == true`.
- **Mix standard ImGui widgets with LuiGee cockpit controls freely:** Use standard `imgui.*` calls for layout and basic controls (`imgui.TextUnformatted`, `imgui.Button`, `imgui.Checkbox`, `imgui.SliderFloat`, `imgui.SliderInt`, `imgui.InputText`, `imgui.BeginCombo`, `imgui.BeginTable`, `imgui.SameLine`, `imgui.Separator`, `imgui.TreeNode`, `imgui.Image`) right alongside LuiGee's extended controls (`imgui.ToggleButton`, `imgui.Knob`, `imgui.SelectPulldown`, `imgui.TimedTooltip`, `imgui.ButtonLink`, `imgui.FilePickerCombo`, etc.).

```lua
-- Immediate-mode state lives in ordinary Lua variables outside on_build:
local armed   = false
local heading = 270
local callsign = "N172SP"

local wnd = create_luigee_window({
    id = "ap_strip", title = "AP Helper", chrome = "widget", width = 340, height = 210,
    on_build = function()
        local changed
        changed, armed = imgui.ToggleButton("Autopilot Master", armed)
        changed, heading = imgui.SliderInt("Heading", heading, 1, 360, "%d")
        changed, callsign = imgui.InputText("Callsign", callsign, 32)
        if imgui.Button("Sync Heading") then
            command_once("sim/autopilot/heading_sync")
        end
    end,
})
```

#### 4.2.1 Rich Markdown (`imgui.Markdown.Text`) & Inline Styled Text (`imgui.StyledText`)
LuiGee includes two complementary rich-text engines powered by ImGee -- both work inside any ImGui window (`create_luigee_window()` or `float_wnd_create(..., true)`), automatically wire up FlyWithLua's bundled typography fonts (`Section 4.3`), and scale cleanly with window zoom:

1. **Full Markdown (`imgui.Markdown.Text(str)` / `imgui.MD.Text(str)`):** Best for multi-line explanations, checklists, tables, callout cards, and embedded manuals. Supports headings (`#` / `##` / `###`), **bold** (`**text**`), *italic* (`*text*`), inline `` `code` ``, fenced code blocks, bulleted/numbered lists, interactive GFM tables, clickable links (`[label](url)`), floated images, GFM callouts (`> [!NOTE]`, `> [!TIP]`, `> [!IMPORTANT]`, `> [!WARNING]`, `> [!CAUTION]`), and all inline XML tags below.
2. **Pure Inline StyledText (`imgui.StyledText(str)` / `imgui.StyledTextWrapped(str)`):** Best for single-line readouts, status rows, and strings containing underscored identifiers or DataRef paths (such as `sim/cockpit2/gauges_0`). It parses **only** lightweight XML tags (never Markdown `_`, `*`, `#`, or backticks) with unbroken baseline alignment.

| Feature / Tag | Example Syntax | Notes |
| :--- | :--- | :--- |
| **Font Weights & Sizes** | `<b>Bold</b>`, `<i>Italic</i>`, `<code>Mono</code>`, `<small>`, `<tiny>`, `<big>`, `<huge>` | Maps automatically to ImGee's semantic font roles (Section 4.3). |
| **Inline Colors** | `<color=green>ACTIVE</color>`, `<color=#38bdf8>LNAV</color>` | Accepts named colors (`red`, `green`, `amber`, `yellow`, `blue`, `cyan`, `white`, `muted`) or `#rgb` / `#rrggbb` / `#rrggbbaa`. |
| **Status Pills** | `<pill color=#16a34a>ARMED</pill>`, `<pill blue>CTRL</pill>` | Rounded status capsules with automatic high-contrast text. |
| **Badges** | `<badge color="green">READY</badge>`, `<badge=primary>v2.9</badge>` | Compact rectangular/rounded version and category tags. |
| **3D Keycaps** | `<key>Shift+A</key>`, `<kbd>B</kbd>`, `<key>Right</key>` | Renders 3D keyboard keycaps (including vector arrows for `Left`/`Up`/`Right`/`Down` and arrow keys). |
| **Vector Icons** | `<icon arrow-right />`, `<icon check />`, `:gear:` | Crisp resolution-independent vector icons from ImGee's built-in set. |
| **Hover-Delayed Tooltips** | `imgui.TimedTooltip.MD.Text("**Heading**\n\nScroll wheel to adjust.")` | Anti-distraction delayed tooltips with full Markdown support. |
| **Callout Cards** *(Markdown only)* | `> [!TIP]` / `> [!WARNING]` / `> [!CAUTION]` | Tinted left-bordered callout boxes inside `imgui.Markdown.Text()`. |
| **GFM Tables** *(Markdown only)* | `| Item | Status |` with `| :--- | :---: |` | Sortable, resizable tables supporting inline `<key>`, `<pill>`, and `<badge>`. |

*(The same lightweight inline tag vocabulary also powers `console_print(msg, { styled = true })` in Section 2.2.36 and 2D screen bubbles `bubble(x, y, title, ..., { styled = true, accent = "#3b82f6" })` in Appendix A.2.11.)*

For the full widget-by-widget API reference (knobs, toggles, mouse-wheel sliders, pulldowns, file dialogs, semantic style tags, and `create_luigee_window` handle methods), see [Documentation/Guides/FlyWithLua_LuiGee_UX_Guide.pdf](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf) or browse it live inside X-Plane via `Plugins > FlyWithLua > LuiGee UX Guide`.

### 4.3 Fonts and the Named Font Registry (`imgui.PushFont` / `imgui.PopFont`)
Starting with version 2.9.0, FlyWithLua ships bundled scalable TrueType fonts (`Roboto-Light`, `Roboto-Regular`, `Roboto-Medium`, `Roboto-Italic`, and `RobotoMono-Regular`), supports drop-in `.ttf`/`.otf` fonts in `Resources/plugins/FlyWithLua/Custom_Fonts/`, and supports live mid-flight font reloading. The recommended way to select fonts inside an ImGui builder callback is the **Named Font Registry**:
<!-- vspace-ui: 8 -->
```lua
imgui.PushFont("Roboto-Medium-20")
imgui.TextUnformatted("Section Heading")
imgui.PopFont()

-- Or dynamically scale any registered font to any point size at runtime:
imgui.PushFont("Roboto-Regular", 26)
imgui.TextUnformatted("26px Dynamic Text")
imgui.PopFont()
```
<!-- vspace-ui: 8 -->
Bundled names include `"Roboto-Light"`, `"Roboto-Regular"`, `"Roboto-Medium"`, `"Roboto-Italic"`, `"RobotoMono-Regular"`, `"ProggyForever"`, `"ProggyClean"`, and `"default"` (plus any `.ttf`/`.otf` files dropped into `Resources/plugins/FlyWithLua/Custom_Fonts/` or named `Font.<Alias>` entries in `fwl_prefs.ini`). Every loaded font automatically merges all **996 FontAwesome 5 Solid icons** (accessible via `imgui.FA.PLANE`, `imgui.FA.COG`, `imgui.fa("plane-departure")`, or raw UTF-8 codepoints, rasterized on demand by ImGui `1.92.8` with zero upfront VRAM cost). All casing aliases (`imgui.PushFont`, `imgui.push_font`, `imgui_push_font` and corresponding `PopFont` aliases) are supported, and the legacy numeric slot syntax `imgui_push_font(1..9)` remains supported for backward compatibility with older scripts. See [Documentation/Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf](../Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf) for complete details.

### 4.4 Native ImGui Floating Windows (`float_wnd_create`, DIY)
If you prefer to build and control your own window chrome, layout, zoom, theming, and preference saving by hand instead of using `create_luigee_window()`, the lower-level `float_wnd_*` API creates a bare native X-Plane + ImGui host window (`ImgWindow`). Inside its builder callback you still have full access to every `imgui.*` widget, LuiGee extended widget, Markdown/StyledText helper, and named font described in Sections 4.2-4.3.

> [!TIP]
> **Programmatic Zoom, Themes, Glass & Pop-Out:** Managed `create_luigee_window()` handles expose direct methods for zoom (`wnd:set_zoom()` / `wnd:get_zoom()`), `[Fit]` (`wnd:fit()`), themes (`wnd:set_theme()`), glass/opacity (`wnd:set_glass()` / `wnd:set_opacity()`), pop-out (`wnd:pop_out()` / `wnd:pop_in()`), and saved prefs (`wnd:get_pref()` / `wnd:set_pref()`). With raw `float_wnd_create(..., true)`, you drive positioning modes (`float_wnd_set_positioning_mode`), geometry (`float_wnd_set_geometry`), glass (`float_wnd_set_glass`), drag regions (`float_wnd_set_drag_area`), and ImGui font scaling (`imgui.SetWindowFontScale`) yourself.

#### 4.4.1 `wnd = float_wnd_create( width, height, decoration, use_imgui )`
Creates a floating window sized in **boxels** (X-Plane's UI-scaled pixels: 1 boxel = 1 pixel at 100% UI scale, 1.5 pixels at 150%, etc.) and returns its window handle. Pass `use_imgui = true` for a modern ImGui window (Panel Graphics on X-Plane 12.4.4+, OpenGL fallback on older sims).

The `decoration` integer selects the X-Plane window frame:
- **0 (`xplm_WindowDecorationNone`):** No frame and no automatic click interception (click-through).
- **1 (`xplm_WindowDecorationRoundRectangle`):** Standard native X-Plane window frame with title bar, close button, pop-out button, drag, and resize handles.
- **2 (`xplm_WindowDecorationSelfDecorated`):** Frameless, blocks clicks, no resize handles (pair with `float_wnd_set_drag_area()` for custom drag bars).
- **3 (`xplm_WindowDecorationSelfDecoratedResizable`):** Frameless, blocks clicks, with native edge resize handles (used under the hood by LuiGee windows).

#### 4.4.2 Callbacks & Lifecycle
- **`float_wnd_set_imgui_builder( wnd, fn_or_name )`:** Registers the per-frame Lua builder function (passed either as a Lua function reference or a global function name string). Called every frame while the window is visible with `(wnd, x, y)` -- where `wnd` is the window handle (useful when sharing one builder across multiple windows) and `x, y` are the window's bottom-left screen coordinates (normally ignored for ImGui code, which uses its own window-local coordinates).
- **`float_wnd_set_onclose( wnd, fn_or_name )`:** Registers a cleanup callback invoked when the user closes the window (`function(wnd)`). Do not call `imgui.*` functions or use `wnd` after close -- the underlying window is already destroyed.
- **`float_wnd_destroy( wnd )`:** Programmatically destroys a floating window.
- **`float_wnd_set_title( wnd, "Title" )`:** Sets the X-Plane / OS window title bar text.
- **`float_wnd_set_visible( wnd, visible )` / `visible = float_wnd_get_visible( wnd )`:** Shows, hides, or queries window visibility without destroying the window.

#### 4.4.3 Geometry, Positioning, Pop-Out & VR
- **`float_wnd_set_position( wnd, x, y )`:** Sets the window's bottom-left position in boxels.
- **`w, h = float_wnd_get_dimensions( wnd )`:** Returns the current window width and height in boxels.
- **`l, t, r, b = float_wnd_get_geometry( wnd )` / `float_wnd_set_geometry( wnd, l, t, r, b )`:** Reads or sets the full window rectangle (handles in-sim boxels, popped-out OS pixels, and VR width/height automatically).
- **`float_wnd_set_resizing_limits( wnd, min_w, min_h, max_w, max_h )`:** Constrains interactive resizing bounds.
- **`float_wnd_set_positioning_mode( wnd, mode [, monitor_idx] )`:** Switches window positioning mode programmatically -- e.g. `0` (free in-sim), `4` (`xplm_WindowPopOut` to pop out to an OS window), `5` (`xplm_WindowVR`), or `6` (`xplm_WindowCenterOnMonitor`).
- **`float_wnd_set_gravity( wnd, left, top, right, bottom )`:** Controls how the window anchors when the X-Plane monitor resizes.
- **`float_wnd_is_popped( wnd )`, `float_wnd_is_vr( wnd )`, `float_wnd_is_front( wnd )`, `float_wnd_bring_to_front( wnd )`, `float_wnd_get_xplm_handle( wnd )`:** Query current window mode/focus state, raise to front, or obtain the raw `XPLMWindowID`.

#### 4.4.4 Custom Chrome, Glass, Cursors, Scrolling & Images
- **`float_wnd_set_glass( wnd, enabled [, opacity [, saturation]] )`:** Enables or disables translucent HUD glass backdrop on a DIY window.
- **`float_wnd_set_drag_area( wnd, left, top, right, bottom )` / `float_wnd_clear_drag_area( wnd )` / `float_wnd_is_moving( wnd )`:** Defines a custom title-bar drag rectangle on self-decorated (`decoration = 2` or `3`) windows and checks if a drag is in progress.
- **`float_wnd_begin_chrome_body( wnd, ... )` / `float_wnd_end_chrome_body( wnd )`:** Low-level helpers for building custom two-zone fixed-chrome + scrollable-body layouts (see Section 9 of the [LuiGee UX Guide](../Guides/FlyWithLua_LuiGee_UX_Guide.pdf)).
- **`float_wnd_set_imgui_cursor_handling( wnd, enabled )` / `float_wnd_get_imgui_cursor_handling( wnd )`:** Enables or disables ImGee dynamic mouse cursors (`Hand`, `ResizeEW`, `ResizeNS`) on the window.
- **`float_wnd_set_scrolling( wnd, enabled )`:** Enables or disables native mouse-wheel scrolling dispatch for the window.
- **`img_id = float_wnd_load_image( path )` / `float_wnd_delete_image( img_id )`:** Loads an image texture (PNG/JPG/BMP) once at script startup for display with `imgui.Image(img_id, w, h)`, and frees it when no longer needed.

#### 4.4.5 Minimal DIY ImGui Example
```lua
local diy_wnd = float_wnd_create(360, 180, 1, true)
float_wnd_set_title(diy_wnd, "DIY ImGui Window")
float_wnd_set_resizing_limits(diy_wnd, 240, 120, 800, 600)

local clicks = 0
float_wnd_set_imgui_builder(diy_wnd, function(wnd)
    imgui.Markdown.Text("**DIY ImGui Window** -- clicks: `" .. clicks .. "`")
    if imgui.Button("Click Me") then
        clicks = clicks + 1
    end
end)
```
See `imgui_hello_world.lua` in `Scripts (disabled)/` for a complete runnable script.

<!-- pagebreak -->

## 5. Modern XPLM SDK APIs (v2.9.0+)
Starting with version 2.9.0, FlyWithLua adds reload-safe custom X-Plane menus (`XPLMMenus`), stateless plugin queries (`XPLMPlugin`), and modern X-Plane 12 SDK wrappers (**XPSDK 4.0-4.4+** / `XPLM 400-440+`; see the `SDK_VERSION` table in Section 2.1) covering DataRef enumeration/introspection, weather queries, multi-device FMS flight plans (also listed in Section 8.2), live hardware modifier keys, and Pro license status.

All `XPLM 400-440+` APIs are resolved dynamically at runtime via `DynaXPLM` (`XPLMFindSymbol()`), with zero load-time import dependencies on X-Plane 12 symbols. The same plugin binary loads cleanly on X-Plane 11 and older X-Plane 12 versions, returning `nil`, `false`, or performing a safe no-op whenever a newer symbol is absent. For full examples and return-table field references, see [Documentation/Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf](../Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf) or open `Plugins > FlyWithLua > Modern XPLM API Guide` directly inside X-Plane.

### 5.1 Runtime Capability and Version Checks

#### 5.1.1 `available = XPLMHasSymbol( "symbol_name" )`
Returns `true` if the running X-Plane simulator exports the named XPLM C function, or `false` otherwise.

#### 5.1.2 `xp_ver, xplm_ver, host_id = XPLMGetVersions()`
Returns the running X-Plane version (e.g. `12400`), XPLM SDK version (e.g. `440` or `303` on X-Plane 11), and host application ID.

---

### 5.2 Plugin Queries (XPLMPlugin)

#### 5.2.1 `count = XPLMCountPlugins()`
Returns the total number of loaded plugins.

#### 5.2.2 `plugin_id = XPLMGetNthPlugin( index )`
Returns the plugin ID at 0-based *index*, or `XPLM_NO_PLUGIN_ID` (`-1`).

#### 5.2.3 `plugin_id = XPLMFindPluginBySignature( "signature" )`
Finds a plugin by its unique signature string (e.g. `"com.leecbaker.datareftool"`). Returns `XPLM_NO_PLUGIN_ID` (`-1`) if not loaded.

#### 5.2.4 `enabled = XPLMIsPluginEnabled( plugin_id )`
Returns `true` if the specified plugin is currently enabled.

#### 5.2.5 `name, path, signature, description = XPLMGetPluginInfo( plugin_id )`
Returns four strings describing the specified plugin (or `nil` if the ID is invalid).

---

### 5.3 DataRef Enumeration and Inspection (XPSDK 4.0 / XPLM 400 -- X-Plane 12.0+)

#### 5.3.1 `count = XPLMCountDataRefs()`
Returns the total number of registered DataRefs in X-Plane 12 (or `nil` on X-Plane 11).

#### 5.3.2 `refs = XPLMGetDataRefsByIndex( offset, count )`
Returns a 1-based Lua array of DataRef handles starting at 0-based *offset* (clamped safely to the total count), or `nil` on X-Plane 11.

#### 5.3.3 `info = XPLMGetDataRefInfo( DataRef )`
Returns a table with fields `name`, `type` (bitmask matching `xplmType_*`), `writable` (boolean), and `owner` (plugin ID), or `nil` if unavailable or invalid.

---

### 5.4 Reload-Safe Custom Menus (XPLMMenus)
Scripts can create and manage native X-Plane menus inside the `Plugins` menu, the `Aircraft` menu, or custom submenus without using raw FFI. FlyWithLua tracks every menu item and submenu created by scripts, protects its own index-0 entry under `Plugins`, and automatically tears down all script-created menus leaf-first on **Reload Scripts** and plugin disable.

- `menu_id = XPLMFindPluginsMenu()` and `menu_id = XPLMFindAircraftMenu()`
- `menu_id = XPLMCreateMenu(name, parent_menu, parent_item, handler [, menu_ref])` -- `handler` may be a Lua function `function(menu_ref, item_ref)`, a global function name string, or `nil`.
- `XPLMDestroyMenu(menu_id)`
- `idx = XPLMAppendMenuItem(menu_id, item_name [, item_ref [, deprecated]])`
- `idx = XPLMAppendMenuItemWithCommand(menu_id, item_name, cmd_ref_or_name)`
- `XPLMAppendMenuSeparator(menu_id)`
- `XPLMSetMenuItemName(menu_id, index, new_name [, deprecated])`
- `XPLMCheckMenuItem(menu_id, index, check_state_or_bool)` -- Sets the check state: `0` (`xplm_Menu_NoCheck`, no check), `1` (`xplm_Menu_Unchecked`, unchecked), or `2` (`xplm_Menu_Checked`, checked); also accepts boolean `true` (`2` / checked) or `false` (`1` / unchecked).
- `state = XPLMCheckMenuItemState(menu_id, index)` -- Returns the integer `XPLMMenuCheck` state: `0` (`xplm_Menu_NoCheck`), `1` (`xplm_Menu_Unchecked`), or `2` (`xplm_Menu_Checked`).
- `XPLMEnableMenuItem(menu_id, index, enabled)`
- `XPLMRemoveMenuItem(menu_id, index)` and `XPLMClearAllMenuItems(menu_id)`

---

### 5.5 Weather Queries (XPSDK 4.0 / 4.2 / 4.4 -- X-Plane 12.0+)

#### 5.5.1 `metar = XPLMGetMETARForAirport( "icao" )`
Returns the current METAR string for the given ICAO airport code in X-Plane 12 (or `nil` if unavailable).

#### 5.5.2 `wx = XPLMGetWeatherAtLocation( lat, lon, alt_m )`
Returns a Lua table populated with X-Plane's atmospheric weather data at the given latitude, longitude, and MSL altitude in meters (or `nil` on X-Plane 11 or if no weather data is available). FlyWithLua automatically matches the `XPLMWeatherInfo_t` structure size to the running X-Plane 12 version (12.0, 12.1.4+, or 12.4.4+), exposing base fields (`temperature_ambient_c`, `dewpoint_c`, `pressure_alt`, `visibility`, `wind_layers`, `cloud_layers`, etc.) plus `XPLM 420` (`temp_layers`, `dewp_layers`, `troposphere_alt`, `troposphere_temp`) and `XPLM 440` (`turbulence`) fields whenever supported. Predefined constants include `XPLM_NUM_WIND_LAYERS`, `XPLM_NUM_CLOUD_LAYERS`, `XPLM_NUM_TEMPERATURE_LAYERS`, `XPLM_WIND_UNDEFINED_LAYER`, and `XPLM_TEMP_UNDEFINED_LAYER`.

---

### 5.6 Live Modifier Keys & Pro License Status (XPSDK 4.4 / XPLM 440 -- X-Plane 12.4.4+)

#### 5.6.1 `flags, shift, ctrl, alt, is_live = get_modifier_keys( [fall_back] )` / `XPLMGetModifierKeys( [fall_back] )`
Queries the live hardware modifier keys at any time (inside flight loops, commands, or ImGui builders -- not limited to `do_on_keystroke`). Returns the `XPLMKeyFlags` bitmask (`xplm_ShiftFlag` = `1`, `xplm_OptionAltFlag` = `2`, `xplm_ControlFlag` = `4`, `xplm_CapsLockFlag` = `32`) plus convenience booleans `shift`, `ctrl` (Ctrl or macOS Cmd), `alt`, and `is_live`:

- **`get_modifier_keys([fall_back])`** *(and `imgui.GetModifierKeys([fall_back])` / `imgui.get_modifier_keys([fall_back])`)* defaults to `fall_back = true`: uses X-Plane's native `XPLMGetModifierKeys()` (`XPLM 440`) on X-Plane 12.4.4+ across macOS, Windows, and Linux, and automatically falls back to live OS modifier polling on older X-Plane builds (`is_live` reports whether live polling is active). Pass `false` for strict XPLM 440-only behavior (`nil` when unavailable).
- **`XPLMGetModifierKeys([fall_back])`** defaults to `fall_back = false` (strict XPLM 440 semantics: returns `nil` on pre-12.4.4 X-Plane unless you explicitly pass `true` to opt into OS fallback).

#### 5.6.2 `status = XPLMGetProLicenseStatus()`
Returns `xplm_ProLicense_Unknown` (0), `xplm_ProLicense_NotLicensed` (1), or `xplm_ProLicense_Licensed` (2) on X-Plane 12.4.4+ (returns `xplm_ProLicense_Unknown` on older X-Plane builds).

<!-- pagebreak -->

## 6. Fmod sound
Starting with version 2.8.0 FlyWithLua will be adding Fmod support to reflect that change with X-Plane 12. Besides the info provided here there will a Fmod_Demo.lua script showing how to start using Fmod. Starting with version 2.8.9 we are using the X-Plane Fmod SDK and supporting com1, interior, ui and master buses. If more are needed in the future they can be added but wanted to start smaller to reduce the chances of issues. One of the bigest changes for that Fmod will provide is to increase the number of types of sound files you can now load with FlyWithLua. Currently that number is 20 including wav, mp3, oog. For a complete list please check here https://www.fmod.com/docs/2.02/api/core-api-sound.html#fmod_sound_type.

### 6.1 Loading sounds
To use the sound system, you first have to load a sound file into memory. I have tested wav, mp2 and ogg but others should work as well.

You fill the sound system table by loading a sound file and remembering the position inside the table. The first sound you load gets number 0 (zero), as this is typical for C++ plugins (FlyWithLua is written in C/C++).

#### 6.1.1 `table position = load_fmod_sound( filename )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *filename* = The name of the sound file to load.

This function loads a sound file into the sound system table and gives back the index value. This is an example:
<!-- vspace-ui: 8 -->
```lua
tenft_wav = load_fmod_sound(SYSTEM_DIRECTORY .. "Resources/sounds/alert/10ft.wav")
```
<!-- vspace-ui: 8 -->
### 6.2 Using the sounds from the sound table
After you filled the sound system table with sound files you can use the sounds by using these functions:

#### 6.2.1 `play_sound_on_com1_bus(table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This function plays a sound file on com1 bus at the given index. This is an example:
<!-- vspace-ui: 8 -->
```lua
play_sound_on_com1_bus(tenft_wav)
```
<!-- vspace-ui: 8 -->
### 6.3 Stopping sounds

#### 6.3.1 `stop_sound_on_com1_bus()`
This function stops the playing of FlyWithLua Fmod sound on com1 bus.

### 6.4 Fmod Com1 Bus Volume Dataref
This the dataref that FlyWithLua creates to adjust the FlyWithLua com1 channel group volume. It is a float and can be negitive to make the sound lower.

#### 6.4.1 `"FlyWithLua_Com1ChannelGroup/Volume"`

### 6.5 Fmod Com1 Bus Mute Dataref
This the dataref that FlyWithLua creates to mute the FlyWithLua Com1 channel group sound. It is a bool with true being muted and false for the sound to be heard.

#### 6.5.1 `"FlyWithLua_Com1ChannelGroup/Mute"`

### 6.6 Using the sounds from the sound table
After you filled the sound system table with sound files you can use the sounds by using these functions:

#### 6.6.1 `play_sound_on_interior_bus(table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This function plays a sound file on interior bus at the given index. This is an example:
<!-- vspace-ui: 8 -->
```lua
play_sound_on_interior_bus(tenft_wav)
```
<!-- vspace-ui: 8 -->
### 6.7 Stopping sounds

#### 6.7.1 `stop_sound_on_interior_bus()`
This function stops the playing of FlyWithLua Fmod sound on interior bus.

### 6.8 Fmod Interior Bus Volume Dataref
This the dataref that FlyWithLua creates to adjust the FlyWithLua interior channel group volume. It is a float and can be negitive to make the sound lower.

#### 6.8.1 `"FlyWithLua_InteriorChannelGroup/Volume"`

### 6.9 Fmod Interior Bus Mute Dataref
This the dataref that FlyWithLua creates to mute the FlyWithLua channel group sound. It is a bool with true being muted and false for the sound to be heard.

#### 6.9.1 `"FlyWithLua_InteriorChannelGroup/Mute"`

### 6.10 Using the sounds from the sound table
After you filled the sound system table with sound files you can use the sounds by using these functions:

#### 6.10.1 `play_sound_on_ui_bus(table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This function plays a sound file on ui bus at the given index. This is an example:
<!-- vspace-ui: 8 -->
```lua
play_sound_on_ui_bus(tenft_wav)
```
<!-- vspace-ui: 8 -->
### 6.11 Stopping sounds

#### 6.11.1 `stop_sound_on_ui_bus()`
This function stops the playing of FlyWithLua Fmod sound on ui bus.

### 6.12 Fmod Ui Bus Volume Dataref
This the dataref that FlyWithLua creates to adjust the FlyWithLua ui channel group volume. It is a float and can be negitive to make the sound lower.

#### 6.12.1 `"FlyWithLua_UiChannelGroup/Volume"`

### 6.13 Fmod Ui Bus Mute Dataref
This the dataref that FlyWithLua creates to mute the FlyWithLua channel group sound. It is a bool with true being muted and false for the sound to be heard.

#### 6.13.1 `"FlyWithLua_UiChannelGroup/Mute"`

### 6.14 Using the sounds from the sound table
After you filled the sound system table with sound files you can use the sounds by using these functions:

#### 6.14.1 `play_sound_on_master_bus(table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This function plays a sound file on master bus at the given index. This is an example:
<!-- vspace-ui: 8 -->
```lua
play_sound_on_master_bus(tenft_wav)
```
<!-- vspace-ui: 8 -->
### 6.15 Stopping sounds

#### 6.15.1 `stop_sound_on_master_bus()`
This function stops the playing of FlyWithLua Fmod sound on master bus.

### 6.16 Fmod Master Bus Volume Dataref
This the dataref that FlyWithLua creates to adjust the FlyWithLua master channel group volume. It is a float and can be negitive to make the sound lower.

#### 6.16.1 `"FlyWithLua_MasterChannelGroup/Volume"`

### 6.17 Fmod Master Bus Mute Dataref
This the dataref that FlyWithLua creates to mute the FlyWithLua Master channel group sound. It is a bool with true being muted and false for the sound to be heard.

#### 6.17.1 `"FlyWithLua_MasterChannelGroup/Mute"`

<img src="../images/manual/FMOD_Logo.png" align="center" width="200" alt="FMOD Logo" nocaption />

<!-- pagebreak -->

## 7. OpenAL sound
Since version 2.3 FlyWithLua supports OpenAL sound. The OpenAL sound system is part of X-Plane, so no additional library or module is needed. But before you play a sound, you must understand how the sound system works.

### 7.1 Buffers, Sounds and Listeners
If you are familiar with OpenAL, you know that the sound system uses tree parts, buffers, sounds and listeners. FlyWithLua combines these different parts into one table, where all the sound stuff is stored. So forget everything you know about OpenAL and think about sound as system represented by only one big table. If you force FlyWithLua to write a debug file, you will see the sound system table (if it contains sounds).

---

### 7.2 Loading and defining sounds
To use the sound system, you first have to load a sound file into memory. At the moment, only WAV files are allowed, no MP3 or OGG files.

You fill the sound system table by loading a WAV file and remembering the position inside the table. The first sound you load gets number 0 (zero), as this is typical for C++ plugins (FlyWithLua is written in C/C++).

#### 7.2.1 `table position = load_WAV_file( filename )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *filename* = The name of the WAV file to load.

This function loads a WAV file into the sound system table and gives back the index value. This is an example:
<!-- vspace-ui: 8 -->
```lua
rotate_sound = load_WAV_file(SCRIPT_DIRECTORY .. "sounds/rotate.wav")
```
<!-- vspace-ui: 8 -->
After you have loaded a sound file, you can define some parameters to the sound, like the loop, pitch and gain value. By default, a sound is only played once (loop = `false`), with normal pitch (pitch = 1.0) and full gain (gain = 1.0). If you want other than the default values, modify them with these functions:

#### 7.2.2 `let_sound_loop( table position, boolean value )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *boolean value* = This has to be `true`, if the sound should loop, else `false`.

#### 7.2.3 `set_sound_pitch( table position, float value )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *float value* = The value for the pitch. The default value is 1.0 for an unmodified, normal pitch.

#### 7.2.4 `set_sound_gain( table position, float value )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *float value* = The value for the gain. The default value is 1.0 for full gain.

Here is an example:
<!-- vspace-ui: 8 -->
```lua
-- load sound "cabin crew, prepare for landing"
cc_prepare_landing_sound = load_WAV_file(SCRIPT_DIRECTORY .. "sounds/ccprepland.wav")
-- fast speaking, helium breathing pilot whispering
set_sound_pitch(cc_prepare_landing_sound, 1.8)
set_sound_gain(cc_prepare_landing_sound, 0.25)
```
<!-- vspace-ui: 8 -->
#### 7.2.5 `unload_all_sounds( )`
This will unload all sounds from memory. After this the sound system table is enpty and all your stored index values are useless.

FlyWithLua uses this function to clean up the memory before reloading all scripts. You should avoid to directly access this cleanup, if you want to share your script, or other scripts of the users can be crashed by killing there sounds.

#### 7.2.6 `replace_WAV_file(table position, filename )`
1. *table position* = The index value, where your file is stored into the sound system table. Index values starts from 0 (Zero).
2. *filename* = The name of the WAV file to load.

This function loads a WAV file into a given position of the sound system table. The position must contain a sound file, as this function only replaces the WAV buffer in memory. You can't create a new element in the sound system table.

You can use this to adjust the content of sounds. This is an example:
<!-- vspace-ui: 8 -->
```lua
...

-- load sound "Good morning Sir"
welcome_sound = load_WAV_file(SCRIPT_DIRECTORY .. "sounds/goodmorning.wav")

...

function teach_copilot_Frisian()
    replace_WAV_file(welcome_sound, SCRIPT_DIRECTORY .. "sounds/moinmoin.wav")
end
```

---

### 7.3 Using the sounds from the sound table
After you filled the sound system table with WAV files and all parameters are defined, you can use the sounds by using these functions:

#### 7.3.1 `play_sound( table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This functions starts playing the sound at the given index. If the loop parameter is set to `false` (the dafault value), playing will stop automatically, else it will restart from the beginning until you stop the sound.

#### 7.3.2 `stop_sound( table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This functions stops the sound at the given index. This is especially useful, if the sound is forced to loop. FlyWithLua will *not* remember the position (duration) where you stop the sound.

#### 7.3.3 `pause_sound( table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This functions pause the sound at the given index. This is especially useful, if the sound is forced to loop. FlyWithLua will remember the position (duration) where you pause the sound. When you call the `play_sound()` function the next time, it will continue at this position (duration).

#### 7.3.4 `rewind_sound( table position )`
1. *table position* = The index value, where your sound is stored into the sound system table. Index values starts from 0 (Zero).

This functions rewinds the sound at the given index. In other words, the sound will continue at the beginning position, if you restart playing.

<!-- pagebreak -->

## 8. XPLMNavigation
You can use all functions from the XPLMNavigation SDK Part delivered by Sandy Barbour. Get more info on it here:

[https://developer.x-plane.com/sdk/XPLMNavigation/](https://developer.x-plane.com/sdk/XPLMNavigation/)

When you use the functions in Lua, you will have to use a different spelling, as Lua does not need pointers to return more than one value. The correct spelling is shown in the following function description.

### 8.1 Functions from XPLMNavigation

#### 8.1.1 `nav_reference = XPLMGetFirstNavAid()`

#### 8.1.2 `next_nav_reference = XPLMGetNextNavAid( inNavAidRef )`

#### 8.1.3 `first_nav_reference = XPLMFindFirstNavAidOfType( inType )`

#### 8.1.4 `last_nav_reference = XPLMFindLastNavAidOfType( inType )`

#### 8.1.5 `nav_reference = XPLMFindNavAid( inNameFragment, inIDFragment, inLat, inLon, inFrequency, inType)`

#### 8.1.6 `outType, outLatitude, outLongitude, outHeight, outFrequency, outHeading, outID, outName = XPLMGetNavAidInfo( inRef )`

#### 8.1.7 `index_count = XPLMCountFMSEntries()`

#### 8.1.8 `index = XPLMGetDisplayedFMSEntry()`

#### 8.1.9 `index = XPLMGetDestinationFMSEntry()`

#### 8.1.10 `XPLMSetDisplayedFMSEntry( inIndex )`

#### 8.1.11 `XPLMSetDestinationFMSEntry( inIndex )`

#### 8.1.12 `outType, outID, outRef, outAltitude, outLat, outLon = XPLMGetFMSEntryInfo( inIndex )`

#### 8.1.13 `XPLMSetFMSEntryInfo( inIndex, inRef, inAltitude)`

#### 8.1.14 `XPLMSetFMSEntryLatLon( inIndex, inLat, inLon, inAltitude)`

#### 8.1.15 `XPLMClearFMSEntry( inIndex )`
If you have to use inType or outType, you will have to manage integer values, not strings. You can use the variables (Lua does not know constants) `XPLM_NAV_NOT_FOUND`, `xplm_Nav_Unknown`, `xplm_Nav_Airport`, `xplm_Nav_NDB`, `xplm_Nav_VOR`, `xplm_Nav_ILS`, `xplm_Nav_Localizer`, `xplm_Nav_GlideSlope`, `xplm_Nav_OuterMarker`, `xplm_Nav_MiddleMarker`, `xplm_Nav_InnerMarker`, `xplm_Nav_Fix`, `xplm_Nav_DME` and `xplm_Nav_LatLon`.

The value `outReg` from `XPLMGetNavAidInfo( inIndex )` will not be returned by Lua, because it's useless for your script. If you want a ninth value, you will always get a `nil` value.

---

### 8.2 Multi-Device FMS Flight Plans (XPSDK 4.1 / XPLM 410 -- X-Plane 12.1+)
Starting with version 2.9.0, FlyWithLua exposes all 13 **XPSDK 4.1** (`XPLM 410`, X-Plane 12.1+; see the `SDK_VERSION` table in Section 2.1) multi-device FMS flight-plan functions. These are resolved dynamically at runtime via `DynaXPLM`, so scripts remain safe on X-Plane 11 and older X-Plane 12 builds (returning `nil`, `false`, or performing a safe no-op when unavailable).

The first argument `inFlightPlan` selects which FMS/GPS flight plan to access using one of the global constants: `xplm_Fpl_Pilot_Primary` (0), `xplm_Fpl_CoPilot_Primary` (1), `xplm_Fpl_Pilot_Approach` (2), `xplm_Fpl_CoPilot_Approach` (3), `xplm_Fpl_Pilot_Temporary` (4), or `xplm_Fpl_CoPilot_Temporary` (5).

#### 8.2.1 `index_count = XPLMCountFMSFlightPlanEntries( inFlightPlan )`

#### 8.2.2 `index = XPLMGetDisplayedFMSFlightPlanEntry( inFlightPlan )`

#### 8.2.3 `index = XPLMGetDestinationFMSFlightPlanEntry( inFlightPlan )`

#### 8.2.4 `XPLMSetDisplayedFMSFlightPlanEntry( inFlightPlan, inIndex )`

#### 8.2.5 `XPLMSetDestinationFMSFlightPlanEntry( inFlightPlan, inIndex )`

#### 8.2.6 `XPLMSetDirectToFMSFlightPlanEntry( inFlightPlan, inIndex )`

#### 8.2.7 `outType, outID, outRef, outAltitude, outLat, outLon = XPLMGetFMSFlightPlanEntryInfo( inFlightPlan, inIndex )`

#### 8.2.8 `XPLMSetFMSFlightPlanEntryInfo( inFlightPlan, inIndex, inRef, inAltitude )`

#### 8.2.9 `XPLMSetFMSFlightPlanEntryLatLon( inFlightPlan, inIndex, inLat, inLon, inAltitude )`

#### 8.2.10 `XPLMSetFMSFlightPlanEntryLatLonWithId( inFlightPlan, inIndex, inLat, inLon, inAltitude, inID )`

#### 8.2.11 `XPLMClearFMSFlightPlanEntry( inFlightPlan, inIndex )`

#### 8.2.12 `ok = XPLMLoadFMSFlightPlan( inDevice, inFmsText )`
Loads an X-Plane `.fms` text string into the specified FMS device (`inDevice`: `0` = pilot, `1` = co-pilot). Returns `true` on success or `false` on failure/unavailability.

#### 8.2.13 `fms_text = XPLMSaveFMSFlightPlan( inDevice )`
Serializes the specified FMS device's active flight plan (`0` = pilot, `1` = co-pilot) and returns it as a Lua string (or `nil` if unavailable).

<!-- pagebreak -->

## 9. Access HID devices
Since version 2.1 of FlyWithLua, you can access HID devices at low level. This is really cool for cockpit builders. Normal users can skip this section.

### 9.1 Pre-defined variables

#### 9.1.1 `NUMBER_OF_HID_DEVICES`
Integer value showing the number of HID devices, you can access from FlyWithLua.

#### 9.1.2 `ALL_HID_DEVICES`
All HID devices found are stored in a table `ALL_HID_DEVICES`. The table has elements indexed from 1 to `NUMBER_OF_HID_DEVICES`. Each elements has sub-elements. You can see all sub-elements when you write a debug file. Here is an example of the first HID device on my Windows 7 development system:
<!-- vspace-ui: 8 -->
```lua
ALL_HID_DEVICES[1].vendor_id         = 1103 (0x44f)
ALL_HID_DEVICES[1].product_id          = 45322 (0xb10a)
ALL_HID_DEVICES[1].release_number      = 1280 (0x500)
ALL_HID_DEVICES[1].interface_number    = -1 (0xffffffff)
ALL_HID_DEVICES[1].usage_page          = 1 (0x1)
ALL_HID_DEVICES[1].usage               = 4 (0x4)
ALL_HID_DEVICES[1].path                = \\?\hid#vid_044f&pid_b10a#7&5a04db4&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}
ALL_HID_DEVICES[1].serial_number       = ?
ALL_HID_DEVICES[1].manufacturer_string = Thrustmaster
ALL_HID_DEVICES[1].product_string      = T.16000M
```

---

### 9.2 HID related functions
To access to HID devices, FlyWithLua uses a C-library [HIDAPI](http://www.signal11.us/oss/hidapi/) from Alan Ott, Signal 11 Software. As Lua isn't C, the function calls are different.

#### 9.2.1 `table, number = create_HID_table()`
1. *table* = A table to be filled with the complete info about all HID devices found.
2. *number* = An integer representing the number of elements in the table.

Every time Lua restarts, it will generate a table and a number as a global variable set like shown above. The code line to do this is:

`ALL_HID_DEVICES, NUMBER_OF_HID_DEVICES = create_HID_table()`

If you plug a device in or out, the global variables won't change. As most of the pre-defined variables, they are filled when Lua (re)starts. There are dynamic pre-defined variables like `MOUSE_X`, `MOUSE_Y`, `SCREEN_WIDTH` or `SCREEN_HIGHT`, but a dynamic filled variable consumes more CPU time. As pluggin in and out devices is not a typical behavior of simulator pilots during flight, the decision was not to listen to HID plugging events.

The function `create_HID_table()` will replace all the enumeration stuff from the original [HIDAPI](http://www.signal11.us/oss/hidapi/) library. Just examine the table `ALL_HID_DEVICES` if you need info generated by the following functions **not implemented** into FlyWithLua:

`hid_enumerate()` and `hid_free_enumerate()`

#### 9.2.2 `device = hid_open( vendor_ID, product_ID )`
1. *device* = A C-pointer to the object generated by the HIDAPI function to handle the HID device (a userdata variable).
2. *vendor_ID* = The vendor ID of the device you want to open, an integer number.
3. *product_ID* = The product ID of the device you want to open, an integer number.

This will open the first device matching to your given IDs. Unlike the original library HIDAPI you can't search for a serial number. This is a limitation to Lua, that can't handle wchar strings. Use the next function, if you need to access a discrete device from a set of unique devices:

#### 9.2.3 `device = hid_open_path( path )`
1. *device* = A C-pointer to the object generated by the HIDAPI function to handle the HID device (a userdata variable).
2. *path* = The path representing the device you want to open. This string can be taken from the global variable like: `ALL_HID_DEVICES[`*n*`].path`.

#### 9.2.4 `hid_close( device )`
1. *device* = The pointer to the devices, given by the opening function.

This function closes a connection to a HID device. When Lua restarts, it automatically closes all open connections to HID devices. It's not a good way to create code, but if you like you can forget to close the connections and let Lua do the work.

#### 9.2.5 `hid_write( device, report ID, value, ... )`
1. *device* = The pointer to the devices, given by the opening function.
2. *report ID* = The report ID you want to write. For devices which only support a single report, this must be set to 0 (zero).
3. *value, ...* = A set of integer values (range 0 to 255) to be written.

FlyWithLua will automatically count the number of values you give to the function `hid_write`, unlike the original HIDAPI library, you can't give a string plus number of elements.

#### 9.2.6 `nov, variable, ... = hid_read_timeout( device, nov wanted, milliseconds )`
1. *nov* = A variable to store the number of values returned by the function. If the number is lower than the number of variables you want to be filled, the variables without a return value are filled with `nil` (typical to Lua).
2. *variable, ...* = A list of variables to store the values in.
3. *device* = The pointer to the devices, given by the opening function.
4. *nov wanted* = The number of values you want to receive.
5. *milliseconds* = The timeout in milliseconds the functions waits until receive process is canceled.

You must provide a set of variables to store every byte of the returned message, not a single string variable. If you are familiar to the original HIDAPI library, this may be unusual to you.

#### 9.2.7 `nov, variable, ... = hid_read_timeout( device, nov wanted )`
The same as above, but without a timeout. If the device declines to answer, the simulator will freeze. As this is normally not wanted, set the device connection to non-blocking:

#### 9.2.8 `success = hid_set_nonblocking( device, nonblock )`
1. *success* = A variable to check if the execution was successfully. If the function does it's job right, the return value will be 0 (zero), otherwise it returns -1.
2. *device* = The pointer to the devices, given by the opening function.
3. *nonblock* = Defines if the connection should be non-blocking (set this value to 1) or blocking (set this value to 0).

#### 9.2.9 `nobw = hid_send_feature_report( device, report ID, value, ... )`
1. *nobw* = The number of bytes written by the function. Use it to control, if the function completes it's job as expected. The number of bytes should be equal to the number of values plus one for the report ID. In case of an error, it will return -1.
2. *device* = The pointer to the devices, given by the opening function.
3. *report ID* = The report ID you want to write. For devices which only support a single report, this must be set to 0 (zero).
4. *value, ...* = A set of integer values (range 0 to 255) to be written.

This function sends a feature report to the HID device.

Time for an example? Let's set the brightness of a Saitek BIP panel to 80%.
<!-- vspace-ui: 8 -->
```lua
-- define the brightness we want to set (range 0 to 100)
BIP_brightness = 80

-- vendor ID and product ID for a BIP = 0x6a3 and 0xb4e
my_first_BIP = hid_open( 0x6a3, 0xb4e )

-- check if the device was opened and set brightness
if my_first_BIP == nil then
  print("Oh, no! We can't find our BIP panel!")
else
  -- 0xb2 = report ID for brightness
  hid_send_feature_report( my_first_BIP, 0xb2, BIP_brightness )
end

-- close the connection to the device
hid_close( my_first_BIP )
```
<!-- vspace-ui: 8 -->
As you can see, we ignored the return value ot the function `hid_sent_feature_report()`. This is allowed, and we control the function by observing the panel brightness with our eyes.

#### 9.2.10 `nobw = hid_send_filled_feature_report( device, report ID, nobts, value, ... )`
1. *nobw* = The number of bytes written by the function. Use it to control, if the function completes it's job as expected. The number of bytes should be equal to the number of values plus one for the report ID. In case of an error, it will return -1.
2. *device* = The pointer to the devices, given by the opening function.
3. *report ID* = The report ID you want to write. For devices which only support a single report, this must be set to 0 (zero).
4. *nobts* = The number of bytes to send. If you give too less values, it will be filled up with zeros.
5. *value, ...* = A set of integer values (range 0 to 255) to be written.

This function sends a feature report to the HID device like the one above. The only difference is, that it can fill up the data to send with zeros to a given lenght of data.

#### 9.2.11 `nobr, report ID, variable, ... = hid_get_feature_report( device, novw )`
1. *nobr* = Number of bytes received (including the report ID).
2. *report ID* = The report ID the device sends.
3. *variable, ...* = A list of variables to store the values in.
4. *device* = The pointer to the devices, given by the opening function.
5. *novw* = Number of values we want to receive. This will **not** include the report ID!

Never confuse the number of bytes with the number of values. If you want to receive a feature report containing four bytes of data, use this line of code:

`novr, report_id, one, two, three, four = hid_get_feature_report(my_device, 4)`

---

### 9.3 The Arcaze USB module
If you want to build your own home cockpit, but you don't like the prebuild systems, why not building your own design. With a little USB board you are able to communicate with FlyWithLua using USB HID feature reports. I will demonstrate this with an example using the Arcaze USB board and his additional display driver board. Both are relative cheap hardware and you can order it here:

[http://simple-solutions.de](http://simple-solutions.de)

Of course this will work with every other hardware too, so why should you use the Arcaze USB device? Because it's very well documented:

[http://wiki.simple-solutions.de/en/products/Arcaze/Arcaze-USB/Arcaze-USB_SDK/Feature_Report_Protocol](http://wiki.simple-solutions.de/en/products/Arcaze/Arcaze-USB/Arcaze-USB_SDK/Feature_Report_Protocol)

In FlyWithLua there is a module to access the Arcaze device via USB HID feature reports. Even if you have absolutely no idea of feature reports, it's very easy to use the Arcase with the included module. The first thing to do is loading the module, if you want to get access to it.

`require "arcaze"`

Start your script with this line, to load the module.

Then you will have to connect to the device. Let's say you have only one Arcaze connected, so we can do this:

`my_arcaze = arcaze.open_first_device()`

Please remember to start all commands from a module with the name of the module and a dot between the name and the command.

After that, the variable `my_arcase` will contain a handle to the device. If you have more than one device, this is the way you identify them.

If the pins A1 and A2 are connected to a rotary encoder, we can read it's relative position value.

`encoder_value = arcaze.read_encoders( my_arcaze )`

Now we want to show the value of the encoder on the seven-segment-display. We connect a six element display to the display driver 32 board at channel "2A". First we init the display driver:

`arcaze.init_display( my_arcaze, "2A", 15, 6)`

This little line of code shows the value:

`arcaze.show(my_first_arcaze, "2A", 0xff, encoder_value)`

Repeat the reading and writing every frame to play around with the little Arcaze board.

Here are all functions the arcaze module provides:

#### 9.3.1 `device = arcaze.open_first_device()`
1. *device* = The pointer to the devices, or -1 if it fails to open the Arcaze USB.

This will open the first Arcaze USB board FlyWithLua will find. If there is no Arcaze to open, the function will return -1 instead of the device handler.

#### 9.3.2 `A1, A2, A3, ..., B19, B20 = arcaze.read_pins( device )`
1. *A1, A2, A3, ..., B19, B20* = The variables to be filled with the pins values (0 or 1).
2. *device* = The pointer to the devices, given by the opening function.

This will fill up to 40 variables with the value 0 (zero) or 1 (one), depending on the input pins on the Arcaze Board. The first variable will be filled depending on the two pins labled `A1`, the second depending on `A2` and so on. If the pin pair is connected (closed), than a value of 1 is returned, else the value is 0 (and the pin pair isn't connected or open).

Use the underscore to skip a value. If the pin pairs `A3` and `A4` are connected to a rotary encoder, and `A1`, `A2` and `A5` should control battery, avoinics and generator switch, than you can write a little script like this:
<!-- vspace-ui: 8 -->
```lua
require "arcaze"

-- open the device
my_arcaze = arcaze.open_first_device()

-- use DataRefs to control the sim
DataRef("battery", "sim/cockpit/electrical/battery_on", "writable")
DataRef("avoinics", "sim/cockpit/electrical/avionics_on", "writable")
DataRef("generator", "sim/cockpit/electrical/generator_on", "writable", 0)

-- set the DataRefs by reading pin pairs A1, A2 and A5
do_every_frame("battery, avoinics, _, _, generator = arcaze.read_pins( my_arcaze )")
```
<!-- vspace-ui: 8 -->
#### 9.3.3 `ADC1, ADC2, ADC3, ADC4, ADC5, ADC6 = arcaze.read_ADCs( device )`
1. *ADC1, ADC2, ADC3, ADC4, ADC5, ADC6* = The variables to be filled with the six ADC values (range 0 to 4095).
2. *device* = The pointer to the devices, given by the opening function.

Read out the six analog values as 12-bit integer values. This is used to connect potis to X-Plane.

#### 9.3.4 `E1, E2, E3, ..., E19, E20 = arcaze.read_encoders( device )`
1. *E1, E2, E3, ..., E19, E20* = The variables to be filled with the encoder values (range 0 to 65535).
2. *device* = The pointer to the devices, given by the opening function.

Encoders must be connected to pairs of pin pairs. The first encoder `E1` must be connected to the pin pairs `A1` and `A2`, the last encoder `E20` must be connected to the pin pairs `B19` and `B20`.

The rotary encoder logic of the Arcaze USB board will produce a relative value between 0x0000 and 0xffff. It will count all positive and negative edges of both channels, so normally it makes 4 steps for each turn. The values can start whereever they want, so don't expect 0x0000 when the device is pluged into the USB port. See the example script `little arcaze radio.lua` to see the usage of rotary encoders in detail.

#### 9.3.5 `arcaze.set_all_pins_for_input( device )`
1. *device* = The pointer to the devices, given by the opening function.

All 40 pin pairs can be used as inputs or outputs. This function will set all pin pairs to input mode. Use it before defining the output pins, to make tabula rasa.

#### 9.3.6 `arcaze.set_pin_direction( device, pin, direction )`
1. *device* = The pointer to the devices, given by the opening function.
2. *pin* = The number of the pin pair to be set. Pin pair `A1` is 0, `B20` is 39.
3. *direction* = The direction to be set. Can be "input" or 0 for input direction, else use "output" or 1 for output direction.

This will set the direction of a pin pair. Please remember that the number starts with 0, similar to X-Plane's joystick button numbers, as this is the standard counting of pure C code. You are operating really low level here!

#### 9.3.7 `arcaze.set_pin( device, pin, value )`
1. *device* = The pointer to the devices, given by the opening function.
2. *pin* = The number of the pin pair to be set. Pin pair `A1` is 0, `B20` is 39.
3. *value* = The value to be set. Can be "off" or 0 to open the output, else use "on" or 1 to close the output pins.

This will set a pin pair. Please remember that the number starts with 0, similar to X-Plane's joystick button numbers, as this is the standard counting of pure C code. You should never set a pin that is defined as an input pin!

#### 9.3.8 `arcaze.init_display( device, address, intensity, scan_limit )`
1. *device* = The pointer to the devices, given by the opening function.
2. *address* = The address where the display unit is connected to, for example "1a" (range "1a" to "4b", a string value). The address is printed onto the display driver board.
3. *intensity* = The value for the LED intensity (range 0 to 15).
4. *scan_limit* = The number of digits to be filled (range 4 to 8).

Use this once to initialize the display driver.

#### 9.3.9 `arcaze.init_display( device, address )`
1. *device* = The pointer to the devices, given by the opening function.
2. *address* = The address where the display unit is connected to, for example "1a" (range "1a" to "4b", a string value). The address is printed onto the display driver board.

If you let the intensity and scan limit away, FlyWithLua will guess an intensity of 15 (full) and 8 digits.

The display will show some nonsense data until you use this function:

#### 9.3.10 `arcaze.show( device, address, mask, value_string )`
1. *device* = The pointer to the devices, given by the opening function.
2. *address* = The address where the display unit is connected to, for example "1a" (range "1a" to "4b", a string value). The address is printed onto the display driver board.
3. *mask* = A bit mask of the digits to be set (range 0x00 to 0xff). If unsure, use 0xff.
4. *value_string* = The string to be displayed.

The mask will define the digits to be manipulated as a bit mask. If you say 0xff as the mask, all eight digits will be set.

The value string is a string containing a numeric value. A decimal point "." can be used and the negative sign "-". A space will left the digit blank.

All ports "1a", "2a", "3a" and "4a" are filled from right to left, so you can do this:

`arcaze.show( my_arcaze, "1a", 0xff, "-4")`

But on the left-filled ports, you should write a code like this:

`arcaze.show( my_arcaze, "1b", 0xff, "      -4")`

This code has six spaces in front of the substring "-4", to be shown on the right side of the display.

See the example script `little arcaze radio.lua` to see the usage of seven segment displays.

<!-- pagebreak -->

## 10. Classic and modern mode
*Definition:* All scripts are "modern type" scripts, until you use one of the functions `XPLMSetDatai()`, `XPLMSetDataf()`, `XPLMSetDatad()`, `XPLMSetDatavi()` or `XPLMSetDatavf()`. If a script uses one of these functions, in FlyWithLua version 2.1 the use of `dataref()`, `get()`, `set()` and `set_array()` is prohibited. Since version 2.2.1 you can mix them without any error.

The command `XPLMSetDatab()` (along with `XPLMGetDatab()`, `XPLMCanWriteDataRef()`, `XPLMIsDataRefGood()`, and modern XPLM 400+ APIs) is now available directly in FlyWithLua v2.9.0+ -- see [Documentation/Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf](../Guides/FlyWithLua_Modern_XPLM_API_Guide.pdf) for the complete reference. For quick high-level access, you can also use `get()` and `set()`. Remember that common aircraft strings are already available in the predefined variables `PLANE_ICAO` and `PLANE_TAILNUMBER`.

All modern script files work like a big PLC. You define the DataRefs you want as input and/or output, and FlyWithLua handles all the value transfer from/to the simulator. No worry about different types, clean code with perfect readability. But all the comfort you get will cost a little bit of performance. If you are a performance fetishist wanting to squeeze out your CPU, but you only have poor skills in C/C++, then you will probably want to write "classic mode" script files.

Or in shorter words, classic mode leaves away the comfort and gives DataRef handling to your responsibility. A big chance to get a super fast, ugly to read script code.

### 10.1 Reading classic functions
To pull a value out of the simulator, you must use one of the following functions, depending on the type of the DataRef.

#### 10.1.1 `variable = XPLMGetDatai( DataRef )`
1. *variable* = The lua variable, you want the value to be pushed in.
2. *DataRef* = The reference(!) of the DataRef you want to read out.

Reading out an integer DataRef. Since v2.9.0, FlyWithLua checks the handle and DataRef type mask before reading and safely returns `0` on a type mismatch.

#### 10.1.2 `variable = XPLMGetDataf( DataRef )`
1. *variable* = The lua variable, you want the value to be pushed in.
2. *DataRef* = The reference(!) of the DataRef you want to read out.

Reading out a float DataRef. Since v2.9.0, FlyWithLua checks the handle and DataRef type mask before reading and safely returns `0.0` on a type mismatch.

#### 10.1.3 `variable = XPLMGetDatad( DataRef )`
1. *variable* = The lua variable, you want the value to be pushed in.
2. *DataRef* = The reference(!) of the DataRef you want to read out.

Reading out a double DataRef. Since v2.9.0, FlyWithLua checks the handle and DataRef type mask before reading and safely returns `0.0` on a type mismatch.

#### 10.1.4 `table = XPLMGetDatavi( DataRef, inIndex, inMax [, one_based] )`
1. *table* = The lua table, you want the value to be pushed in.
2. *DataRef* = The reference(!) of the DataRef you want to read out.
3. *inIndex* = The index where you want to start.
4. *inMax* = The number of values you want to access.
5. *one_based* = Optional boolean (v2.9.0+, default `false`). Pass `true` to populate a native 1-based Lua array (`table[1] .. table[count]`) compatible with `#table` and `ipairs()`.

Reading out an integer DataRef array (pass just `DataRef` with 1 argument to query the total array length). Since v2.9.0, FlyWithLua clamps slices to the real array bounds and supports arrays larger than 100 elements. By default (`one_based` omitted or `false`), the Lua table stores values with the X-Plane index (`inIndex + i`), starting at `0` when `inIndex == 0` -- matching legacy FlyWithLua scripts, where `ipairs()` should be avoided. Pass `true` as the 4th argument in v2.9.0+ to get a standard 1-based Lua array instead.

#### 10.1.5 `table = XPLMGetDatavf( DataRef, inIndex, inMax [, one_based] )`
1. *table* = The lua table, you want the value to be pushed in.
2. *DataRef* = The reference(!) of the DataRef you want to read out.
3. *inIndex* = The index where you want to start.
4. *inMax* = The number of values you want to access.
5. *one_based* = Optional boolean (v2.9.0+, default `false`). Pass `true` for a native 1-based Lua array (`table[1] .. table[count]`).

The same as above, but for float array DataRefs (pass just `DataRef` with 1 argument to query the total array length).

#### 10.1.6 `string or length = XPLMGetDatab( DataRef [, inOffset, inMax] )`
1. *DataRef* = The reference(!) of the byte-array DataRef you want to read.
2. *inOffset* = Optional byte offset (default `0`).
3. *inMax* = Optional maximum byte count.

Added in v2.9.0. With 1 argument, returns the total byte length of the DataRef as an integer. With 2 or 3 arguments (or pass `inOffset = 0` to read from the start), returns a Lua string containing the raw bytes read (may contain embedded NUL bytes). Returns `nil` if the handle is invalid or not a byte-array DataRef.

#### 10.1.7 `writable = XPLMCanWriteDataRef( DataRef )`
Added in v2.9.0. Returns `true` if the DataRef handle is valid and writable, or `false` otherwise.

#### 10.1.8 `valid = XPLMIsDataRefGood( DataRef )`
Added in v2.9.0. Returns `true` if the DataRef handle is still valid in X-Plane, or `false` if it is `nil` or stale.

#### 10.1.9 `userdata variable = XPLMFindDataRef( DataRef Name )`
1. *userdata variable* = The lua variable, you want the reference to be pushed in.
2. *DataRef name* = The name of the DataRef you want to know as a string.

The Lua variable will be filled with a "userdata". This means, that you can't do anything with its value. It's only needed for the XPLM functions.

#### 10.1.10 `userdata variable = XPLMFindCommand( Command Name )`
1. *userdata variable* = The lua variable, you want the reference to be pushed in.
2. *Command name* = The name of the Command you want to know as a string.

The Lua variable will be filled with a "userdata". This means, that you can't do anything with its value. One use case would be to wait until the specified command is not NIL before doing a set_button_assignment as some plugins may create commands during load time. This is an alternative to waiting for a fixed duration in the script for the Command to be created.

#### 10.1.11 `datatype variable = XPLMGetDataRefTypes( DataRef reference )`
1. *datatype variable* = The lua variable, you want the DataRef type to be pushed in.
2. *DataRef reference* = The reference of the DataRef you want to know its type.

The Lua variable will be filled with an integer bitmask showing the type(s) of the DataRef. The DataRef must be given by its reference, not by its name. Since v2.9.0, the following global type-mask constants are predefined for use with `bit.band()`: `xplmType_Unknown` (0), `xplmType_Int` (1), `xplmType_Float` (2), `xplmType_Double` (4), `xplmType_FloatArray` (8), `xplmType_IntArray` (16), and `xplmType_Data` (32).

This is a little example:

![Classic Mode DataRef Example](../images/manual/FWLclassic.jpg)

Forget the rest of the code and look at lines 8 to 25. They show how to handle an array DataRef by reading and manipulation the battery. (In the more modern versions of X-Plane there is in fact more than one battery! But most planes only interact with the first battery.)

As you can see in line 8, the following functions will read references instead of strings. It is not possible to write:

`t = XPLMGetDatavi("sim/cockpit/electrical/battery_array_on", 0, 4)`

You should not pass a DataRef name string directly -- since v2.9.0 FlyWithLua rejects invalid or non-userdata handles safely instead of crashing, but you still need to call `XPLMFindDataRef()` first (and cache the handle rather than calling it every frame).

In line no. 9 you force Lua to print `batref`, the variable holding the reference to the battery DataRef. Lua says "`FlyWithLua Error: nothing to say.`" because a reference is stored as a userdata, and can not be converted into a string, so the automatic converter results in `nil` and the `print()` function can't print it.

---

### 10.2 Writing classic functions
To give values back to X-Plane, use one of these functions:

#### 10.2.1 `XPLMSetDatai( DataRef, variable or value)`
1. *DataRef* = The reference(!) of the DataRef you want to write into.
2. *variable or value* = The lua variable, carrying the value you want to write, or a value directly.

Use this for integer DataRefs.

#### 10.2.2 `XPLMSetDataf( DataRef, variable or value)`
1. *DataRef* = The reference(!) of the DataRef you want to write into.
2. *variable or value* = The lua variable, carrying the value you want to write, or a value directly.

Use this for float DataRefs.

#### 10.2.3 `XPLMSetDatad( DataRef, variable or value)`
1. *DataRef* = The reference(!) of the DataRef you want to write into.
2. *variable or value* = The lua variable, carrying the value you want to write, or a value directly.

Use this for double DataRefs.

#### 10.2.4 `XPLMSetDatavi( DataRef, table, inIndex, inMax [, one_based] )`
1. *DataRef* = The reference(!) of the DataRef you want to write into.
2. *table* = The lua table, carrying the values you want to write, with matching indexes (`table[inIndex + i]` by default, or `table[1 + i]` when `one_based = true`).
3. *inIndex* = The X-Plane array index where you want to start writing.
4. *inMax* = The number of values you want to write.
5. *one_based* = Optional boolean (v2.9.0+, default `false`). Pass `true` to read elements from a standard 1-based Lua array (`table[1] .. table[inMax]`) and write them to X-Plane starting at `inIndex`.

Use this for integer array DataRefs.

#### 10.2.5 `XPLMSetDatavf( DataRef, table, inIndex, inMax [, one_based] )`
1. *DataRef* = The reference(!) of the DataRef you want to write into.
2. *table* = The lua table, carrying the values you want to write, with matching indexes (`table[inIndex + i]` by default, or `table[1 + i]` when `one_based = true`).
3. *inIndex* = The X-Plane array index where you want to start writing.
4. *inMax* = The number of values you want to write.
5. *one_based* = Optional boolean (v2.9.0+, default `false`). Pass `true` to read elements from a standard 1-based Lua array (`table[1] .. table[inMax]`) and write them to X-Plane starting at `inIndex`.

Use this for float array DataRefs.

#### 10.2.6 `XPLMSetDatab( DataRef, string [, inOffset, inCount] )`
1. *DataRef* = The reference(!) of the byte-array DataRef you want to write into.
2. *string* = A Lua string whose raw bytes will be written.
3. *inOffset* = Optional byte offset (default `0`).
4. *inCount* = Optional byte count (defaults to the full length of *string*).

Added in v2.9.0. Writes raw bytes to a writable `xplmType_Data` DataRef. Since v2.9.0, all `XPLMSetData*` functions validate the DataRef handle, type bitmask, and writability (`XPLMCanWriteDataRef`) before writing, safely ignoring invalid or read-only writes instead of crashing.

<!-- pagebreak -->

## 11. The Lua way to access DataRefs
Classic code can be fine and super fast, but it is hard to read (and write). And all the methods to access DataRefs we know until now aren't good Lua code. The classic approach comes from the SDK's C code, so it fakes C-style to Lua. The modern style fakes a PLC and transfers DataRefs to Lua variables. A clever code, but a little bit confusing when we want to access array DataRefs. And it consumes more CPU power.

### 11.1 A magic metatable
The Lua way of life is to use a metatable. Metatables are one of the primary features making Lua unique to other programming languages. FlyWithLua respects this of course, and provides a magic metatable `DATAREF_META_TABLE`.

The magic metatable is defined in the file FlyWithLua.ini:
<!-- vspace-ui: 8 -->
```lua
-- create a magic metatable
DATAREF_META_TABLE = {}
DATAREF_META_TABLE.__index = function(t, key) return peek(t.reference, t.reftype, key) end
DATAREF_META_TABLE.__newindex = function(t, key, value) poke(t.reference, t.reftype, key, value) end
```
<!-- vspace-ui: 8 -->
There are two undocumented functions in this metatable, `peek()` and `poke()`. Don't care about them. You do not need these functions, if you want to write a Lua-style script.

More important is, how the metatable works. It expects two values, `reference` and `reftype` as elements of the table it is attached to.

Let's create an empty table, add the elements needed by the metatable and attach the metatable to the table. In this example, we will access the well known battery DataRef.
<!-- vspace-ui: 8 -->
```lua
battery = {}
battery.reference = XPLMFindDataRef( "sim/cockpit/electrical/battery_array_on" )
battery.reftype = XPLMGetDataRefTypes( battery.reference )
setmetatable( battery, DATAREF_META_TABLE )
```
<!-- vspace-ui: 8 -->
Now we test the code in the FlyWithLua Developer Console (`Plugins > FlyWithLua > Developer Console`):

`print( battery[0] )`

Lua takes a look inside the table `battery`, searching for an element indexed with 0. The table itself does not provide an element with this index.

Lua knows, that a metatable is attached to the table `battery`, so it looks into the metatable for an element with the given index.

As there is no element `DATAREF_META_TABLE[0]`, Lua looks for an element `__index` inside the metatable. An element `__index` can be found as a function, and Lua now calls it this way:

`DATAREF_META_TABLE.__index( battery, 0 )`

And the function finally returns:

`peek( battery.reference, battery.reftype, 0 )`

This is resolved to 0, if the first battery is off, or to 1 if it is on.

Because of `peek()` and `poke()` ignoring the index, if the DataRef points to a single value instead of an array, you can do the same magic access with all DataRefs X-Plane provides. The only circumstance is to give a dummy index of 0 (zero) to all non-array DataRefs.

And if you give an index to a string DataRef, it will begin with the character at the index position (starting at position 0, not 1).

As `peek()` and `poke()` are C-style functions, all indexes will start at 0 (zero), not 1 (like Lua starts array indexes). This behavior was implemented, because of X-Plane's DataRefs will always use 0 for the first index.

To shorten the code, FlyWithLua provides a function to declare a magic table in one single line of code:

#### 11.1.1 `table = dataref_table( DataRef )`
1. *table* = The lua table, you want to contain your magic.
2. *DataRef* = The name of the DataRef as a string.

Creating a new magic table to access the given DataRef, auto detecting the type of the DataRef.

> [!WARNING]
> `dataref_table()` initializes direct access to the DataRef, which conflicts with FlyWithLua's automatic PLC syncing *(see Section 14, "Understanding PLCs")* and therefore forces the script into classic mode.<br/>
> **Never mix `DataRef()` / `dataref()` and `dataref_table()` in the same script file!**

<!-- pagebreak -->

## 12. Manage your joysticks
FlyWithLua was made to replace the plugin `Button2DataRef`, a very popular plugin to manage your button and axis assignments. You can completely replace it with FlyWithLua 2.0.

This section of the quick manual will show a step-by-step creating process of a joystick config script.

### 12.1 Get a basic configuration
The first step is to load your most used plane into the simulator, click into the joystick configuration menu of X-Plane, and setup everything as you want it to be.

Then restart X-Plane (with the same plane). Every time X-Plane is shut down, it saves your last settings in a preference file:

`"/path/to/X-Plane 12/Output/preferences/X-Plane.prf"`

This file keeps all joystick settings for the next run in a non Lua friendly way:
<!-- vspace-ui: 8 -->
```lua
...
_joy_AXIS_use97 0
_joy_AXIS_use98 0
_joy_AXIS_use99 0
_joy_BUTN_use0 sim/autopilot/fdir_on
_joy_BUTN_use1 sim/none/none
_joy_BUTN_use2 sim/view/chase
_joy_BUTN_use3 sim/view/chase
_joy_BUTN_use4 sim/general/zoom_in_fast
_joy_BUTN_use5 sim/general/zoom_out_fast
_joy_BUTN_use6 sim/none/none
...
```
<!-- vspace-ui: 8 -->
You could copy&paste the values out of this code, but there is an easier way. FlyWithLua translates X-Plane's preferences saved inside the `X-Plane.prf` file into a Lua readable script code. The code is written to a file named:

`"/path/to/X-Plane 12/Resources/plugins/FlyWithLua/initial_assignments.txt"`

And yes, it's a "`txt`" file, not a script file, because it is made for copy&paste only.

You will find the lines above translated into:
<!-- vspace-ui: 8 -->
```lua
...
clear_all_button_assignments()
set_button_assignment( (0*40) + 0, "sim/autopilot/fdir_on" )
set_button_assignment( (0*40) + 2, "sim/view/chase" )
set_button_assignment( (0*40) + 3, "sim/view/chase" )
set_button_assignment( (0*40) + 4, "sim/general/zoom_in_fast" )
set_button_assignment( (0*40) + 5, "sim/general/zoom_out_fast" )
...
```
<!-- vspace-ui: 8 -->
FlyWithLua ignores all lines defining axis or buttons to nothing. This is done by the two function calls `clear_all_axis_assignments()` (in line 5) and `clear_all_button_assignments()`.

This prevents you from coding 1600 button assignments and 100 axis assignments.

Write a new script file into the `Scripts` folder and fill it with a copy of the automatic generated configuration code.

---

### 12.2 Define your sticks
As you can see, FlyWithLua has made all button numbers to mathematic exercises. Why that? You can easily see that all your joysticks start with it's first button numbered by a multiple of 40. FlyWithLua prepared the code to use a nice standard function of text editors: "replace".

Go to the beginning of your configuration script and type in a line like this:

`LeftHandSteeringStick = 0`

Then use your editor to replace all "`(0*40)`" with "`LeftHandSteeringStick`".

The result will look similar to this code:
<!-- vspace-ui: 8 -->
```lua
...
LeftHandSteeringStick = 0

clear_all_button_assignments()
set_button_assignment( LeftHandSteeringStick + 0, "sim/autopilot/fdir_on" )
set_button_assignment( LeftHandSteeringStick + 2, "sim/view/chase" )
set_button_assignment( LeftHandSteeringStick + 3, "sim/view/chase" )
set_button_assignment( LeftHandSteeringStick + 4, "sim/general/zoom_in_fast" )
set_button_assignment( LeftHandSteeringStick + 5, "sim/general/zoom_out_fast" )
...
```
<!-- vspace-ui: 8 -->
Now you are prepared to buy a new USB device. If your stick in your left hand starts at button number 160 after you plug in an other joystick device, you will only have to change one line in your code (line 13 in the example above). This is very cool if you are tired of still reconfiguring your setup, while all the other members of the LAN party starts flying.

---

### 12.3 Define type specific assignments
Next step is to define settings, where plane types other than your favorite one need to be reconfigured. If your most used plane is a C172, and you want to fly the MD902 Explorer and a Bell 206 too, define a "helicopter class".

The helicopter needs all "little helpers" like nullzone, sensitivity or augment at value 0.0 - to give maximum control into your hand.

And of course the throttle has to be replaced by a collective.
<!-- vspace-ui: 8 -->
```lua
-- all helicopter will get a unique setting as default
function set_helicopter_assignments()
    set_axis_assignment(12, "collective", "normal")
    set( "sim/joystick/joystick_pitch_nullzone",       0.0 )
    set( "sim/joystick/joystick_roll_nullzone",        0.0 )
    set( "sim/joystick/joystick_heading_nullzone",     0.0 )
    set( "sim/joystick/joystick_pitch_augment",        0.0 )
    set( "sim/joystick/joystick_roll_augment",         0.0 )
    set( "sim/joystick/joystick_heading_augment",      0.0 )
    set( "sim/joystick/joystick_pitch_sensitivity",    0.0 )
    set( "sim/joystick/joystick_roll_sensitivity",     0.0 )
    set( "sim/joystick/joystick_heading_sensitivity",  0.0 )
end
```
<!-- vspace-ui: 8 -->
After these lines of code, you can bind individual Helicopters (or Planes) to your aircraft types:
<!-- vspace-ui: 8 -->
```lua
-- MD902 Explorer (EXPL)
if PLANE_ICAO == "EXPL" then
    set_helicopter_assignments()
end

-- Bell 206 Dreamfoil
if PLANE_ICAO == "B06" then
    set_helicopter_assignments()
end
```
<!-- vspace-ui: 8 -->
If a plane has no ICAO code, go into the Planemaker and correct it. Or you can use the predefined variable `PLANE_TAILNUMBER` instead of `PLANE_ICAO`, if it is unique to this individual aircraft.

The work has to be done manually, there is no automatic way to define classes and bind aircrafts to them. But it is easy to copy some lines and change the values. If you redefine a button command, use the "button advanced" menu of X-Plane. You can copy&paste the command string.

Finish!

From now on you will always start with the right setting in all aircrafts you cover by your script.

---

### 12.4 Lua for cockpit builders
If you build a home cockpit like with Button2DataRef, you may want to bind buttons to DataRefs. This is different to handle, if you are used to write B2D code, but not too complex.

FlyWithLua offers two functions, `button()` and `last_button()`. The function `button()` needs the number of the button as its argument and delivers `true` if the button is pressed, else you get `false` returned. The function `last_buuton()` gives the state one frame ago.

Let's compare some code. First you get the old Button2DataRef code, followed by the Lua code, doing exactly the same.

This is a typical configuration of a switch firing into a joystick button. If it is pressed (on), the battery should be on, else it should be set to off:

```text
#IF BUTTON 13 SWITCHES FROM 1 TO 1 SET sim/cockpit/electrical/battery_on TO 1
#IF BUTTON 13 SWITCHES FROM 0 TO 0 SET sim/cockpit/electrical/battery_on TO 0
```
<!-- vspace-ui: 8 -->
```lua
if button(13) then
   set( "sim/cockpit/electrical/battery_on", 1 )
else
   set( "sim/cockpit/electrical/battery_on", 0 )
end
```
<!-- vspace-ui: 8 -->
Next we want to release the parking brake if button 166 is released:

`#IF BUTTON 166 SWITCHES FROM 1 TO 0 SET sim/flightmodel/controls/parkbrake TO 0`
<!-- vspace-ui: 8 -->
```lua
if not button(166) and last_button(166) then
   set( "sim/flightmodel/controls/parkbrake", 0 )
end
```
<!-- vspace-ui: 8 -->
Remember to put all your "button code" into a function called every frame. This can be done in this way:
<!-- vspace-ui: 8 -->
```lua
function parkbrake_button()
   if not button(166) and last_button(166) then
      set( "sim/flightmodel/controls/parkbrake", 0 )
   end
end

do_every_frame( "parkbrake_button()" )
```
<!-- vspace-ui: 8 -->
Or shorter by using the "`[[`" and "`]]`" string delimiters:
<!-- vspace-ui: 8 -->
```lua
do_every_frame( [[
if not button(166) and last_button(166) then
   set( "sim/flightmodel/controls/parkbrake", 0 )
end]] )
```
<!-- vspace-ui: 8 -->
It will produce an useless empty line of code inside the `do_every_frame()` routine, but this is not a performance issue, as Lua will interpret a byte-code. The byte-code is compiled on the fly and does not contain empty lines or comments slowing down the interpreter.

The next bad thing different to Button2DataRef is, that the function `set()` is much slower than `SET` in B2D code. If you want the speed of Button2DataRef, define a DataRef first. A fast code looks like this:
<!-- vspace-ui: 8 -->
```lua
dataref( "xp_parkbrake", "sim/flightmodel/controls/parkbrake", "writable" )
do_every_frame( [[
if not button(166) and last_button(166) then
   xp_parkbrake = 0
end]] )
```
<!-- vspace-ui: 8 -->
Developers first law: *Good code can prevent your simulator becoming a flip-book*.

As a consequence never use `set()`, `set_array()` or `get()` in code looping every frame.

<!-- pagebreak -->

## 13. Understanding PLCs
A [programmable logic controller](http://en.wikipedia.org/wiki/Programmable_logic_controller) will do his work in endless cycling steps. These steps will loop:

1. Read input values.
2. Do the calculations.
3. Write the output values.

The "modern part" of FlyWithLua works like a PLC. Let's have a look into an example file:
<!-- vspace-ui: 8 -->
```lua
dataref("xp_battery", "sim/cockpit/electrical/battery_on", "writable")
dataref("ro_battery", "sim/cockpit/electrical/battery_on")
xp_battery = 1
print(xp_battery)
print(ro_battery)
```
<!-- vspace-ui: 8 -->
You will get a warning in `Log.txt`, but the script will run. Turn off the battery and reload the script. You will get:

```text
1
0
```

The first printed result is what we expect. The battery was turned on, so after this we get a value of `1` when querying the actual value of the battery. But is it really the actual value of the battery? No, it is the actual value of the variable connected to the battery.

Remember the PLC steps. We are in the calculating step, and as a fact of this, the value isn't transfered from the variable `xp_battery` to the DataRef `"sim/cockpit/electrical/battery_on"` yet. If all calculations are finished, FlyWithLua (who is acting like a PLC) goes to the writing step, pushing all writable variable-DataRef bindings towards X-Plane. (After that it copies all DataRefs to there variables, independent of the writable or readonly state, and comes to the next calculation.)

So the second output is `0` and not `1`, as the variable `ro_battery` was filled with `0` one PLC step before (you turned off the battery before reloading the script).

If you do not "think as a PLC does", you might get unexpected results from your own code.

There are three possible solution. The first is to learn to think like a PLC.

But if you don't like PLCs logic, you can use the functions `get()`, `set()` and `set_array()`. This is the second solution. Look at the screen shot some pages before. The program starts:
<!-- vspace-ui: 8 -->
```lua
dataref("battery", "sim/cockpit/electrical/battery_on", "writable")
set("sim/cockpit/electrical/battery_on", 1)
print(battery)
```
<!-- vspace-ui: 8 -->
The result of this code is (reloading again with batteries off):

`1`

Hey! Is this real? Didn't we say `battery` was filled with the value of `0` during the pulling step before calculation?

Sure, we can try it out by adding a line of code:
<!-- vspace-ui: 8 -->
```lua
dataref("battery", "sim/cockpit/electrical/battery_on", "writable")
print(battery)
set("sim/cockpit/electrical/battery_on", 1)
print(battery)
```
<!-- vspace-ui: 8 -->
The output is now:

```text
0
1
```

Strange! The reason to this behavior is, that `set()` will freeze the calculation, force a push step, does its own manipulation, forces a pull step and gets back to the calculation point, where it freezes the code. This doesn't even sounds complicated, it is enormous time consuming. So if you are a friend of performance, use `set()` only in time-uncritical situations.

The same behavior is shown by `get()` and `set_array()`.

Coming to the third solution to escape from PLC logic. You can write classic mode script files. If you do all the XPLM voodoo on your own, everything goes directly from or to the simulator. But you will have to handle references and types. And you will get no error handling from FlyWithLua.

To be able to handle all three coding styles in a wildly mix of multiple script files, FlyWithLua needs two functions to switch his mode, `begin_classic_mode()` and `end_classic_mode()`.

Please do not care about these two functions in your scripts. Just write script files who use only one mode, a style mix of `dataref()` and `get()`/`set()` (modern mode), or clean XPLM based code (classic mode). FlyWithLua will automatically insert the functions to change the mode if needed. You may check this by writing a debug file to disk.

As switching between modes will consume CPU, sort your scripts. You can start all modern style scripts with an uppercase letter and all classic style scripts with a lowercase letter. This will force only one switch, the minimum if you use both styles. Or name scripts written in one style like a lock and key service in a telephone directory ("`AAAAAA_my_lttle_script.lua`").

<!-- pagebreak -->

## 14. Basic knowledge about DataRefs
If you are unfamiliar to DataRefs, you should read this section, if you already know everything about DataRefs, you can skip it.

DataRefs are the main connection to X-Plane's bowels. Most of them are writable, giving you an enormous feature to tweak the simulator. But you need to know how they work and how to access them.

### 14.1 What are DataRefs?
As your Lua scripts uses global variables, X-Plane itself has it's own "variables". But plugins can't see them, as they are not published to the plugins in a direct way. The plugin SDK/API offers C/C++ code to access the "inner heart" of X-Plane by DataRefs.

**Definition:** A DataRef is a reference to a place in memory, where X-Plane stores a special value. Each DataRef consists of a "folder/file-type" string giving the DataRef it's **name** and the **reference** itself.

---

### 14.2 Find the right DataRefs
Every X-Plane 11 and X-Plane 12 installation automatically ships with up-to-date official listings of all built-in DataRefs and Commands right inside your simulator folder:

- `Resources/plugins/DataRefs.txt` -- Every built-in Laminar Research DataRef, including its type, writability, units, and deprecation notes.
- `Resources/plugins/Commands.txt` -- Every built-in Laminar Research Command and description.

You can also browse the online reference at [https://developer.x-plane.com/datarefs/](https://developer.x-plane.com/datarefs/), or use the free [DataRefTool (DRT)](https://datareftool.com/) plugin inside X-Plane to search and monitor both built-in and third-party aircraft/plugin DataRefs and Commands live in real time.

If you find a useful DataRef, do not stop your search. Sometimes there is more than one DataRef pointing to the same (logical) value. For example there is a DataRef "`sim/cockpit/` `electrical/battery_on`". This DataRef allows you to turn on/off the first battery. But there is another DataRef "`sim/cockpit/electrical/battery_array_on`".

The first DataRef only points to the first battery of the aircraft, whereas the second DataRef points to an array of up to eight batteries. Most single-engine aircraft only simulate one battery, so controlling the first DataRef works fine, while multi-battery aircraft may require the array DataRef.

Always check the version/deprecation notes in `Resources/plugins/DataRefs.txt` (and test with [DataRefTool](https://datareftool.com/)): some older DataRefs exist in X-Plane 11 but are deprecated or replaced by newer `sim/cockpit2/` or X-Plane 12 equivalents.

---

### 14.3 Accessing DataRefs
A very important issue is, that the value in memory the DataRef points to, has a special byte structure. The DataRef itself only points to the first byte, no matter what structure (or length) the value has. It is your part to access the value the right way.

You can see the byte structure in the second column of the official DataRef list. If you find only `int`, `float` or `double`, it is a single value behind the DataRef. If there are brackets behind the type, it is an array of this type.

Only look into the second column to examine the type, not in the name of the DataRef. For example "`sim/cockpit/electrical/battery_array_on`" is an array of eight integer values, but "`sim/weather/cloud_type[2]`" is only one single integer value, not an array of 2 values.

If you want access to a DataRef, you will first have to find out the reference. Use the function `XPLMFindDataRef()` to get the reference. For example:

`battery_ref = XPLMFindDataRef("sim/cockpit/electrical/battery_array_on")`

Now you have the reference address stored in a variable named `battery_ref`. If you want to turn on the third battery, you must access the value stored behind the DataRef like this:
<!-- vspace-ui: 8 -->
```lua
-- find out the reference
battery_ref = XPLMFindDataRef("sim/cockpit/electrical/battery_array_on")

-- fill a table with the values from the DataRef
battery_array = XPLMGetDatavi(battery_ref, 0, 8)

-- change the value representing the third battery
battery_array[2] = 1

-- write the values back to X-Plane
XPLMSetDatavi(battery_ref, battery_array, 0, 8)
```
<!-- vspace-ui: 8 -->
In this code, you change `battery_array[2]` to turn on the third battery. All of X-Plane's arrays start at level 0 (like C/C++ does), not level 1 (like Lua does). The last value is `battery_array[7]`. In the functions `XPLMGetDatavi()` and `XPLMSetDatavi()` your arguments are "0, 8", you start at position 0 and get/set 8 values.

You can get all batteries into one table, do your changes to them, and at the last step write them all back to X-Plane. Between getting and setting the values can be as much of code as you like. But you do not need to get/set them all. If you only want to access to the third value, write a code like this instead:
<!-- vspace-ui: 8 -->
```lua
-- find out the reference
battery_ref = XPLMFindDataRef("sim/cockpit/electrical/battery_array_on")

-- fill a table with the values from the DataRef
battery_array = XPLMGetDatavi(battery_ref, 2, 1)

-- change the value representing the third battery
battery_array[2] = 1

-- write the values back to X-Plane
XPLMSetDatavi(battery_ref, battery_array, 2, 1)
```
<!-- vspace-ui: 8 -->
Keep in mind that you still use a table, even if you want to access a single value. If the DataRef points to an array, you must use the "array-function".

If you use the modern code to access, FlyWithLua will always translate into single values. The same code written in modern style will look like this:
<!-- vspace-ui: 8 -->
```lua
-- define the connection to the third battery
dataref("third_battery_on", "sim/cockpit/electrical/battery_array_on", "writable", 2)

-- change the value of the third battery
third_battery_on = 1
```
<!-- vspace-ui: 8 -->
The modern code style is shorter, but it is impossible to get/set complete arrays at once to/from a Lua table.

---

### 14.4 Observe the DataRef
You should observe the live behavior of a DataRef with [DataRefTool (DRT)](https://datareftool.com/). Sometimes a DataRef (to be exact: the value behind it) will not behave as you expect it to.

Let's have an example. You want to turn on the carb heat if there is ice in the engine. Your code is this:
<!-- vspace-ui: 8 -->
```lua
dataref("carb_heat", "sim/cockpit2/engine/actuators/carb_heat_ratio", "writable", 0)
dataref("icing", "sim/flightmodel/engine/ENGN_crbice", "readonly")

function automatic_carb_heat()
   -- if carb is icing then switch heat on
   if(icing == 1) then
      carb_heat = 1
   else
      carb_heat = 0
   end
end
```
<!-- vspace-ui: 8 -->
Everything seems to be fine, FlyWithLua didn't produce an error message and all other stuff works well. Only your function `automatic_carb_heat()` will not react to ice inside the engine. Let's observe the value of `sim/flightmodel/engine/ENGN_crbice` with DataRefTool.

Your code expects an integer value (yes = 1, no = 0), like the `third_battery_on` in the example above. But `sim/flightmodel/engine/ENGN_crbice` is an array of `float` values, representing a ratio of icing. The values start at zero, but they will grow up slowly. Before they reach a value of `1.0`, your plane usually crashed into ground.

If you absolutely dislike ice in your engine, change the code to:
<!-- vspace-ui: 8 -->
```lua
dataref("carb_heat", "sim/cockpit2/engine/actuators/carb_heat_ratio", "writable", 0)
dataref("icing", "sim/flightmodel/engine/ENGN_crbice", "readonly")

function automatic_carb_heat()
   -- if carb is icing then switch heat on
   if(icing > 0) then
      carb_heat = 1
   else
      carb_heat = 0
   end
end
```
<!-- vspace-ui: 8 -->
As the value for the carb heat is a ratio too, but you are firing all or nothing, you may be too power consuming. In times fuel gets more and more expansive, it might be better to give more power to the carb heat, if there is more ice in the engine. Let your fantasy create a nice mathematic model for the relationship level of ice  -- > level of carb heat.
<!-- vspace-ui: 8 -->
```lua
dataref("carb_heat", "sim/cockpit2/engine/actuators/carb_heat_ratio", "writable", 0)
dataref("icing", "sim/flightmodel/engine/ENGN_crbice", "readonly")

function automatic_carb_heat()
   -- if carb is icing then switch heat on
   if(icing > 0) then
      carb_heat = 0.25 + icing * 3/4
   else
      carb_heat = 0
   end
end
```
<!-- vspace-ui: 8 -->
Now you are using all benefits of `float` ratio values. The world is more than black/white, there are nearly *(As a C/C++ float value is stored into a limited number of bytes, it represents a collection of discrete values.)* unlimited shades of gray.

<!-- pagebreak -->

## 15. Take Lua into consideration
There are some specials Lua offer, a script developer needs to know. In this section, we will show some common mistakes/problems in scripting. If you are familiar with Lua, skip this section.

We will write an example file, not included in the FlyWithLua package. To follow this text, turn on X-Plane and start a text editor. Then copy&paste the examples and see how X-Plane reacts.

### 15.1 Strings inside of strings
Let's start with a typical script. You make a script printing out the solution of the universe.
<!-- vspace-ui: 8 -->
```lua
xyz = 42
do_every_draw("draw_string(50, 500, string.format("The solution is %i", xyz))")
```
<!-- vspace-ui: 8 -->
The script seems to be ok, but FlyWithLua reacts like this (lines copied from Log.txt):
<!-- vspace-ui: 8 -->
```lua
FlyWithLua Info: Lua engine (re)started. LUA_RUN = 2, SDK_VERSION = 210, XPLANE_VERSION = 10101, XPLANE_LANGUAGE = German and XPLANE_HOSTID = 1
FlyWithLua: Load ini file.
FlyWithLua: Searching for Lua script files
FlyWithLua: Sorting Lua script files
FlyWithLua: Start loading script file Resources/plugins/FlyWithLua/Scripts/ALPHA.lua
FlyWithLua Info: No classic commands found inside the file.
FlyWithLua: Lua has crashed, can't execute script file: Resources/plugins/FlyWithLua/Scripts/ALPHA.lua
FlyWithLua: Error loading script file Resources/plugins/FlyWithLua/Scripts/ALPHA.lua
FlyWithLua Debug Info: The Lua stack contains the following elements:
Resources/plugins/FlyWithLua/Scripts/ALPHA.lua:2: ')' expected near 'The'
FlyWithLua Debug Info: Debug file written to "<<x-plane dir>>/FlyWithLua_Debug.txt".
```
<!-- vspace-ui: 8 -->
Lua crashes! The reason is, that you put a string into a string the wrong way. The reason is not, that you forgot a closing bracket. Always think twice when reading an error message!

A string can be set between the char "`"`" (double quotation), but you can also use "`'`" (single quotation). This can set an inner string into an outer string.

The correct script looks like this:
<!-- vspace-ui: 8 -->
```lua
xyz = 42
do_every_draw('draw_string(50, 500, string.format("The solution is %i", xyz))')
```
<!-- vspace-ui: 8 -->
Or you can write it this way:
<!-- vspace-ui: 8 -->
```lua
xyz = 42
do_every_draw("draw_string(50, 500, string.format('The solution is %i', xyz))")
```

---

### 15.2 Multiple line strings
If you want to declare a string over more than one line, you must use the delimiters "`[[`" (at the beginning) and "`]]`" (at the end). This can look like:
<!-- vspace-ui: 8 -->
```lua
xyz = 42
do_every_draw([[draw_string(50, 520, "This is all you need to know:")
draw_string(50, 500, string.format("The solution is %i", xyz))]])
```
<!-- vspace-ui: 8 -->
There are a lot of more tricks handling strings. Please take a look into the [official Lua 5.2 manual](http://www.lua.org/manual/5.2/manual.html#3.1).

---

### 15.3 Global or local variables?
We will now name the script from above to `ALPHA.lua` and write a second script named `BETA.lua`:
<!-- vspace-ui: 8 -->
```lua
xyz = 17

function beta_print_xyz()
    draw_string(50, 450, string.format("BETA: xyz = %i", xyz))
end

do_every_draw("beta_print_xyz()")
```
<!-- vspace-ui: 8 -->
This will produce no error message, all scripts run as they should, but the solution is now 17.

Why? It is because the first line of `BETA.lua` will overwrite variable `xyz` first initialized in line 1 of script `ALPHA.lua` (all scripts are compiled in alphabetical order). All variables used in Lua are global variables, and every code can see and manipulate the variable!

But you can make a variable local. Make it local means, it can't be seen from code outside of the block it is declared in. To declare a local variable, just write "`local`" in front of the first use of the variable. Change `BETA.lua` to:
<!-- vspace-ui: 8 -->
```lua
local xyz = 17

function beta_print_xyz()
    draw_string(50, 450, string.format("BETA: xyz = %i", xyz))
end

do_every_draw("beta_print_xyz()")
```
<!-- vspace-ui: 8 -->
Now the solution switches back to 42. What happened here? The first line of `BETA.lua` declares a local variable `xyz`. The global variable `xyz` from script `ALPHA.lua` still exists, but a local variable will hide a global variable with an identical name. All code inside the active block will now use the local variable instead of the global.

A function defined in the same block will now see the local variable `xyz` of the code block made by the script file (a file is a block of code).

Now we know how clever a script can be written, we will change the code of `ALPHA.lua` too. This will avoid conflicts with scripts using a global variable named `xyz`, even if we do not have a script like this at the moment. But we could get one from a friend or download one from the Internet.
<!-- vspace-ui: 8 -->
```lua
local xyz = 42
do_every_draw([[draw_string(50, 520, "This is all you need to know:")
draw_string(50, 500, string.format("The solution is %i", xyz))]])
```
<!-- vspace-ui: 8 -->
Crash!

Was it not clever to declare every variable as local? What happened now?

The reason is, that the command `do_every_draw()` always creates a totally new block of code, containing all strings from all scripts in it. This block is completely independent to all other code you give to Lua. If you write a debug file, you can see this block inside the file `FlyWithLua_debug.txt` in X-Plane's main directory.

The functions `do_sometimes()`, `do_often()` and `do-every_frame()` behave the same way. `add_macro()` creates two independent blocks of code and `create_command()` creates three independent blocks of code, while `add_ATC_macro()` creates only one.

The trick in `BETA.lua` is, that we call a function `beta_print_xyz()` from the `do_every_draw()` command block. Lua jumps into the function `beta_print_xyz()`. This is a jump into the block automatically created by the file `BETA.lua`.

> [!IMPORTANT]
> A jump from one block into another block (as made by a function call) changes the scope of visible variables when `local` variables are declared!

**Conclusion:** If you want to write code that does not make unwanted side-effects to other scripts, keep all variables local and mask everything you want to be done continuously in a function.

**Next conclusion:** As the function `DataRef()` always creates a global variable, you must write classic code, if you plan to share a script online. You will never know if the user, who downloaded your script, uses the same `DataRef()` binding as your script does. As long as you are the only user of your script, you can do whatever you want. Just like in real life.

---

### 15.4 Tables are tables
If you use tables in Lua, you can't use the name of the table as a variable. This code will fail without a warning (it simply redefines the variable to hold a number instead of a table):
<!-- vspace-ui: 8 -->
```lua
local battery = dataref_table( "sim/cockpit/electrical/battery_on" )
battery = 1
```
<!-- vspace-ui: 8 -->
If you want to turn on the battery, use this code:
<!-- vspace-ui: 8 -->
```lua
local battery = dataref_table( "sim/cockpit/electrical/battery_on" )
battery[0] = 1
```

<!-- pagebreak -->

## 16. Debugging

### 16.1 Built-In Developer Console and Macros Browser (v2.9.0+)
Starting with version 2.9.0, FlyWithLua ships with a native **Developer Console** (`Plugins > FlyWithLua > Developer Console`, command `FlyWithLua/dev_console/toggle`) that replaces both the legacy red windscreen crash text and the 2013 "Enter a line of code" overlay:

- **Live Log & Filtering:** View FlyWithLua info, warnings, errors (with full `script:line` details), `print()` output, and direct `console_print()` output in real time with severity toggles, live text search, script-reload dividers, and selectable copy-to-clipboard lines. Scripts can also open or query the console programmatically with `open_console_window()`, `close_console_window()`, and `is_console_window_open()` (Sections 2.2.36-2.2.37).
- **Interactive `lua>` Prompt:** Execute Lua expressions directly inside the running VM (command `FlyWithLua/dev_console/open_prompt`), inspect DataRefs or globals, use live as-you-type autocomplete (Lua globals, `table.member`, `obj:method` via metatable `__index`, `:commands`, and XP12 DataRefs inside quotes), step through persistent command history (`Up`/`Down` in 1-line mode; clickable arrow buttons or `Alt+Up`/`Alt+Down` in **Multi** mode; or double-click any `> ...` log line to recall it), or run built-in console meta-commands such as `:reload`.
- **Quarantine Controls:** Toggle Developer Mode (disable auto-quarantine) and return quarantined scripts with one click directly from the console's Quarantine menu.
- **Run File Browser (`Run File`):** Open an in-cockpit modal Lua file browser (with 1-click folder presets for `Scripts (disabled)/`, the FlyWithLua folder, and the X-Plane root folder, plus a **`/`** shortcut or clickable **`Path:`** bar to jump straight to any OS path) to pick and execute any `.lua` or `.fwl` script safely via `run_script()` (Section 2.2.55) -- preventing accidental double-loads of already-running scripts and reporting any registered macros or commands right in the console. Works cleanly in both 2D and VR.

Version 2.9.0 also adds a native **Searchable Macros Browser** (command `FlyWithLua/macros/browse`), offering live search, sorting, inline switch-macro toggles (with automatic checked-state synchronization), and automatic overflow pagination for legacy `Macros` and `ATC` menus when many scripts register items.

---

### 16.2 FlyWithLua_debug.txt and Custom Debug Code
To domesticate the beast is a hard job sometimes. If you are searching an error inside your code, FlyWithLua also gives you a classic diagnostic dump. Just click the menu entry `Write Debug file`. It writes a file `FlyWithLua_debug.txt` into X-Plane's main directory. You may observe the file with a text editor able to recognize changes.

Inside the file you will find the content of Lua's stack, the list of DataRefs handled by the plugin and the content of the internal tables used by the plugin.

The debug info will show all global variables too. They are shown as name plus value. The debug info ends with a list of all global tables and functions. A lot of information to dive deep into FlyWithLua's bowels.

If this is still not enough, and you need to look into a local variable or need a continuous observation of a variable, write a debug code like this (debugging the example one section before):
<!-- vspace-ui: 8 -->
```lua
dataref("carb_heat", "sim/cockpit2/engine/actuators/carb_heat_ratio", "writable", 0)
dataref("icing", "sim/flightmodel/engine/ENGN_crbice", "readonly")

function automatic_carb_heat()
   -- debug the variable
   my_debug_string = string.format("before: icing = %f, carb_heat = %f", icing, carb_heat)

   -- if carb is icing then switch heat on
   if(icing == 1) then
      carb_heat = 1
   else
      carb_heat = 0
   end
   my_debug_string = my_debug_string .. string.format(" ==> after: icing = %f, carb_heat = %f", icing, carb_heat)
end

do_often("automatic_carb_heat()")

do_every_draw("if my_debug_string then draw_string(20, 20, my_debug_string) end")
```
<!-- vspace-ui: 8 -->
This example is pretty overobserved, but it shows how to observe more than one variable more than one time.

Please recognize the code in line 19. If you do not use the `if` statement, FlyWithLua will crash, when the first drawing frame has nothing to draw. If you don't like the `if` statement in the last line, start the script with:

`my_debug_string = "No values at the moment."`

After you solved the problem, simply remove the debug code.

<!-- pagebreak -->

## 17. Integrate foreign libraries
FlyWithLua provides a lot of features and functions, but there may be some function missing, and you want to integrate a foreign library filling the hole.

Some libraries are easy to integrate. All you have to do is, to place the related files into the `Modules` folder. If you choose a binary file, it must be compiled with MinGW on Windows or GnuCC on Linux or Macintosh. Windows binaries end with `.dll`, Linux and Macintosh binaries end with `.so` (it is important on Linux, that you copy the files into the `Modules` folder, FlyWithLua will not search in your Linux library path).

We will look at two libraries made by Gerald Franz, [LuaXML](http://viremo.eludi.net/LuaXML/index.html) and [proteaAudio](http://viremo.eludi.net/proteaAudio/proteaaudiolua.html), to show the integration on an example.

For the LuaXML library, we only need to download it and copy the files `LuaXML.lua` and `LuaXML_lib.dll` (or `LuaXML_lib.dll`) from the downloaded ZIP archive into the `Modules` folder.

To integrate the proteaAudio library, we do the same for the binary file (`proAudioRt.dll` or `proAudioRt.so`), but we have to do something more.

Using the library in a script file will force you not only to load the module (with a code line containing `require("proAudioRt")`). You will also have to initialize and close the sound device. This can be done in a script for sure, but if multiple scripts use the same sound module and each script opens and closes the sound device independent from the other scripts, your set of scripts will fail.

To avoid a fail like this, FlyWithLua gives you two files in it's main folder you can edit, `user.ini` and `user.exit`.

During startup, the script `user.ini` will be executed. So fill this script with code like this:
<!-- vspace-ui: 8 -->
```lua
-- load the sound library and init it
require("proAudioRt")
if proAudio.create() then
  logMsg("FlyWithLua Info: Sound engine is running.")
else
  logMsg("FlyWithLua Error: Can't init the sound library!")
end
```
<!-- vspace-ui: 8 -->
And shut down the sound device inside the file `user.exit`:
<!-- vspace-ui: 8 -->
```lua
-- shot down sound engine
proAudio.destroy()
logMsg("FlyWithLua Info: Sound engine is down.")
```
<!-- vspace-ui: 8 -->
Now every script behaves like the sound library was "battery included" in FlyWithLua.

The LuaXML library is included into FlyWithLua. If you want to use proteaAudio, you will have to integrate it as described. Two example files for proteaAudio are included into FlyWithLua, to help you making the first steps with this library.

---

## 18. Statically linking lib's into FlyWithLua plugin binary.
This is from the commit from Alexander Zhirov explaining the benifit of statically linking lib's.

This is the safest way to ensure that the binary module is both compiled and linked against exactly the same version of LuaJIT as used by FlyWithLua.

The conventional method [1] of building and linking binary Lua modules does not work well in case of FlyWithLua. Normally the host executable would provide a Lua implementation and any binary Lua module is supposed to link against symbols exported from the host at runtime. This is impossible in case of X-Plane and FlyWithLua because FWL is a dynamically loaded binary itself. Moreover, it is most likely to be not the only plugin with Lua code (e.g. aircraft using XLua or SASL), so we must not export Lua symbols into public space to avoid messy conflicts.

All in all, it is the safest for us to link whatever binary Lua modules we want to support and resort to dynamically loaded binaries only in a worst case (e.g. users adding their own modules).

All those considerations, however, don't impact normal, non-binary Lua modules, since linking is no concern for them.

[lua-users.org/wiki/BuildingModules](http://lua-users.org/wiki/BuildingModules)

---

## 19. LuaXML
There is a example script "test xml library LuaXML.lua" and its helper "test.xml" found in the "Resources/plugins/FlyWithLua/Scripts (disabled)" folder.

[LuaXML - LuaRocks](https://luarocks.org/modules/djerius/luaxml)

---

## 20. Luasocket
There is a example script "test_luasocket.lua"  found in the "Resources/plugins/FlyWithLua/Scripts (disabled)" folder.

[LuaSocket](https://github.com/diegonehab/luasocket)

---

## 21. Sol2
There are two example scripts: `imgui_hello_world.lua` in `Resources/plugins/FlyWithLua/Scripts (disabled)/` and `floating_wnd_reference_test.lua` in `Resources/plugins/FlyWithLua/Scripts (disabled)/Legacy_OpenGL/`.

[Sol2 GitHub](https://github.com/ThePhD/sol2)

<!-- pagebreak -->

## 22. Scripts (Quarantine) folder
To try to reduce the number of the red "Lua Stopped" posts we are using a new method to find and quarantine bad scripts. When FlyWithLua starts it looks at each script to see if any syntax or dataref issues and if it finds them it will move the script to the "Scripts (Quarantine)" folder.

If it finds at least one it will say "bad fly with lua scripts have been quarantined look in Log dot text file for more information" and put an information line on the top of the screen. It also adds information to the Log.txt file in as much detail as FlyWithLua can find.

This is our first attempt at trying to find errors and we know that there are errors that will be missed but in future versions will try to find more. We now have a common place that if we can find them they will be put preventing FlyWithLua from stopping.

After FlyWithLua has been running for 20 seconds if it finds scripts in the "Scripts (Quarantine)" folder it will say and display "Please check your quarantined scripts folder" to let you know that some of your scripts have been quarantined and you need to find out why.

To help with this a new menu item called "Return all quarantined Lua scripts" moves the scripts found  in "Scripts (Quarantine)" folder to the "Scripts" folder after you have found the issues. I would next turn on the "Show Dev Console" so you can see new entries in the Log.txt file. Then click on the "Reload all Lua script files" and look to see if all the errors are gone.

A second menu item has been added for developers called "Disable moving bad scripts to Quarantine" allowing them to turn off this feature while developing scripts.

If you are having trouble with a script being put into the "Scripts (Quarantine)" folder and you can't find the reason follow this procedure to help.

From the X-Plane menu click on Developer > Show Dev Console

From the X-Plane menu click on Plugins > FlyWithLua > Return all quarantined Lua scripts.

From the X-Plane menu click on Plugins > FlyWithLua > Reload all Lua script files.

Look in the Dev Console for any line that starts with "FlyWithLua Error:" If it is not obvious as to what is wrong follow the next steps.

From the X-Plane menu click on Plugins > FlyWithLua > Disable moving bad scripts to Quarantine.

From the X-Plane menu click on Plugins > FlyWithLua > Reload all Lua script files.

Lua will stop and also create a FlyWithLua_Debug.txt file that hopefully you can now see your issue in the Dev Console.

---

## 23. fwl_prefs.ini file
FlyWithLua reads `Resources/plugins/FlyWithLua/fwl_prefs.ini` at startup so users and developers can customize default plugin behavior without editing scripts. Any line starting with a semicolon (`;`) is treated as a comment.
<!-- vspace-ui: 8 -->
```ini
;DeveloperMode = 0 Disabled  = 1 Enabled (disable auto-quarantine)
DeveloperMode = 0

;VerboseMode = 0 Disabled  = 1 Enabled
VerboseMode = 0

;ImguiDebugPopup = 0 Disabled  = 1 Enabled
ImguiDebugPopup = 0

;ImguiMouseCursors = 0 Disabled  = 1 Enabled (dynamic ImGui mouse cursors)
ImguiMouseCursors = 1

;EnableScriptSubfolders = 0 Disabled (Scripts/ root only)  = 1 Enabled (1-level subfolders)
EnableScriptSubfolders = 1

;SubfolderSetsScriptDirectory = 0 SCRIPT_DIRECTORY = Scripts/ root
;SubfolderSetsScriptDirectory = 1 SCRIPT_DIRECTORY = script's subfolder (default)
SubfolderSetsScriptDirectory = 1

;CheckForUpdates = 0 Disabled  = 1 Enabled (startup SkunkCrafts update check)
CheckForUpdates = 1

;Default baked sizes for bundled/custom ImGui fonts (pixels)
ImguiFontSize1 = 13
ImguiFontSize2 = 16
ImguiFontSize3 = 20

;ProggyCleanDefault = 0 ProggyForever (scalable)  = 1 ProggyClean (classic bitmap)
ProggyCleanDefault = 0

;UseCustomFonts = 0 Disabled  = 1 Enabled (legacy slots 1..9)
UseCustomFonts = 0
ImguiCustomFont1 = Roboto-Light.ttf
ImguiCustomFont2 = Roboto-Regular.ttf
ImguiCustomFont3 = Roboto-Medium.ttf

;Optional Named Font Aliases (loaded from Custom_Fonts/):
; Font.<AliasName> = <FontFileName.ttf>, <SizeInPixels>
; Font.Heading = Roboto-Medium.ttf, 24
```
<!-- vspace-ui: 8 -->
Setting `DeveloperMode = 1` disables automatic movement of failing scripts into `Scripts (Quarantine)`. Setting `ImguiDebugPopup = 0` hides the ImGui debug popup for non-developers. See [Documentation/Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf](../Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf) and [Documentation/Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf](../Guides/FlyWithLua_Script_Subfolders_and_Skunkcrafts_Guide.pdf) for additional details on font aliases, script subfolders, and SkunkCrafts update checking.

---

## 24. 64-bit Architecture
FlyWithLua NG+ runs exclusively on 64-bit X-Plane 11 and X-Plane 12 (across macOS Universal 2 Apple Silicon/Intel, Linux x86_64, and Windows x64).

- **Standard Script Extension:** Use `.lua` for all new scripts (`.lua64` is still recognized for backwards compatibility with legacy scripts).
- **`SYSTEM_ARCHITECTURE`:** Always returns `64` (retained for backwards compatibility with older scripts).
- **Native 64-bit C/C++ Libraries (`package.cpath`):** When loading an external native module via `require("MyLib")`, FlyWithLua searches `Modules/` for `MyLib_64.dll` (Windows) or `MyLib_64.so` (macOS/Linux) as well as standard `.dll`/`.so` names. *(Built-in libraries such as `LuaXML` and `LuaSocket` are already statically linked into the FlyWithLua binary.)*

<!-- pagebreak -->

## 25. Q&A
At the end of this little manual, I will answer to some popular questions.

### 25.1 My script doesn't work. What can I do?

#### 25.1.1 Check the debug info file and Log.txt
Take a look into the file Log.txt provided by X-Plane. The easy way is clicking on X-Plane's menu item "special -- >show dev console", the more complex way is to use a text editor or a command line tool like tail. Search the end of the file `Log.txt` for error reports generated by FlyWithLua.

If FlyWithLua provides error or warning messages while loading or executing your script, pass the messages through your brain, take your conclusions and edit your script file to eliminate the problem.

If Lua stops working, it will automatically write a debug file in X-Plane's main directory called `FlyWithLua_debug.txt`. This file will also help to understand what's going wrong. If it wasn't generated automatically, force a generation by clicking on "Plugins -- >FlyWithLua -- >Write Debug file".

#### 25.1.2 Check for conflicts to other scripts
If the analysis made above didn't solve your problem, move all other scripts to the disabled folder and restart Lua. If the problem disappears, you might have a conflict to other scripts. Move the other scripts back to the active scripts folder one by one and restart Lua after each file movement.

By this way, you will find out the scripts, who causes the conflict. Compare the code of all scripts causing the error. In most cases you will use a variable with a global scope in more than one script. Rename the variable in one of the scripts or make them local.

Do this only for "normal" variables, not for variables connected to DataRefs. If a DataRef is connected to more than one variable, rename all variables of this DataRef to be unique. FlyWithLua prints a warning message into the `Log.txt` file, if a DataRef is connected to multiple variables.

#### 25.1.3 I really can't solve it!
Then ask for assistance. Most X-Plane related forums in the Internet will provide a developer corner.

---

### 25.2 How to ask the developer of FlyWithLua for help?
If nobody can solve your problem, you may ask me for some help. Write a mail to:

carsten.lynker@gmail.com

Your mail should use the word "FlyWithLua" in it's subject line and must have a meaningful subject, otherwise it will be deleted without reading.

The body of your mail must describe your problem in detail. As I have no time for an endless Q&A ping-pong, a mail without a detailed report of your problem will move directly into dev/null.

Attached to the mail, you must send the `FlyWithLua_debug.txt` file and all lines of your `Log.txt` file starting with "FlyWithLua" (make a tail | grep on Mac or Linux or use mTail on Windows). And of course attach your script.

If you are using foreign binary libraries  --  forget it. I will not execute foreign binaries on my development system. If you use plain Lua modules in your script, not included to FlyWithLua, attach them as well.

A reaction to a mail can take several days (or weeks if I am busy). Keep in mind that this is my hobby, not my job.

---

### 25.3 Is the debug file privacy safe?
`FlyWithLua_Debug.txt` dumps all simple global Lua variables, your joystick/HID configuration, and relevant lines from `Log.txt`. If any script stores personal credentials, API tokens, or private account details in global Lua variables, remove them manually from `FlyWithLua_Debug.txt` before sharing the file on a forum or with another developer.

---

### 25.4 Where are the Splines?
Splines are a nice feature of Button2DataRef, but FlyWithLua does not provide spline functions. Button2DataRef isn't able to calculate math expressions. So you must use splines. In most cases splines are slower than direct formulas.

If you want to script a relationship defined by data points, take a look on this website:

[http://arachnoid.com/polysolve/index.html#The_Program](http://arachnoid.com/polysolve/index.html#The_Program)

It will help you to find a low-order polynomial expression to calculate your relationship.

If you want to make a mixture spline, where half way of your input device divides the mixture by 1/4 to 3/4, enter these data points into the website:

```text
0 0
0.5 0.75
1 1
```

Click on the "Output Form" button to get a result like this:
<!-- vspace-ui: 8 -->
```lua
Mode: normal x,y analysis
Polynomial degree 2, 3 x,y data pairs.
Correlation coefficient (r^2) = 1.0000000000000004
Standard error = 4.742874840267547e-16
Coefficient output form: mathematical function:

f(x) = -1.6653345369377348e-016 * x^0
     +  2.0000000000000027e+000 * x^1
     + -1.0000000000000027e+000 * x^2

Copyright (c) 2012, P. Lutus -- http://arachnoid.com. All Rights Reserved.
```
<!-- vspace-ui: 8 -->
The value -1.6653345369377348e-016 represents nearly nothing, so your script can use a calculation like this:

```lua
y = 0*x^0 + 2*x^1 + (-1)*x^2
y = 2*x - x^2
```

---

### 25.5 Feature requests
If you need a feature FlyWithLua doesn't provide, you can start your own trunk of development, as this is allowed by the license we use *(See section "License" for detailed info.)*. But please first try to ask, if we implement your wish into the official FlyWithLua project. This can help to protect users getting confused by thousands of different flavors of Lua Scripting plugins.

---

### 25.6 Can I store Lua files inside the aircraft's folder?
Not by default. You should leave an aircraft as it is, to avoid surprising behavior when you (or X-Plane) update the plane. But if you want to store all your joystick configuration inside the aircraft's folder, write a "loader" script into the script folder and fill it like this:
<!-- vspace-ui: 8 -->
```lua
dofile(AIRCRAFT_PATH .. "my_joystick_configuration.lua")
```
<!-- vspace-ui: 8 -->
Then this script will load the other script, but make sure that every plane you load has a file that can be read. It can be empty, if you have no Lua code for that plane.

---

### 25.7 I want full access to X-Plane's plugin SDK!
The plugin SDK is a complete interface to X-Plane from Delphi, C or C++, but not from Lua. FlyWithLua offers native Lua wrappers for the most common plugin SDK APIs -- including (since v2.9.0) reload-safe `XPLMMenus`, hardened `XPLMDataAccess` byte arrays and `XPLM 400` DataRef inspection, `XPLMPlugin` queries, `XPLMWeather`, `XPLM 410` multi-device FMS flight plans, and `XPLM 440` live modifier keys and Pro license status. For anything beyond the built-in wrappers, you may want direct C access.

The nice side effect of choosing LuaJIT (unified on modern LuaJIT 2.1 across macOS, Linux, and Windows as of v2.9.0) as the Lua engine of FlyWithLua is that you can take advantage of the FFI library. It allows access to every C-function from Lua, and you can declare C-types to be used in Lua code. For documentation of FFI see:

[http://luajit.org/ext_ffi.html](http://luajit.org/ext_ffi.html)

Let's make an example. Reloading the scenery is possible, even if there is no XPLMReloadScenery() function provided by FlyWithLua. We will create a macro doing the reload:
<!-- vspace-ui: 8 -->
```lua
-- load the XPLM library
local ffi = require( "ffi" )
local XPLM = ffi.load( "XPLM" )

-- define the XPLMReloadScenery() C-function to be used from Lua
ffi.cdef( "void XPLMReloadScenery(void)" )

-- define a global function (macros can only access global functions)
function reload_scenery()
    XPLMSpeakString("Please wait, X-Plane is reloading the scenery. Don't panic! The simulator will freeze for a moment.")
    XPLM.XPLMReloadScenery()
end

-- create the macro
add_macro( "Reload the scenery", "reload_scenery()" )
```
<!-- vspace-ui: 8 -->
Other example files can be found in the `Scripts (disabled)` folder.

If you want to use the FFI access to the plugin SDK in more than one script, you can collect all definitions of the C-functions in a Lua module and start your script with:

`require "name of your module"`

---

### 25.8 Using Lua For Windows
If you don't like the extreme fast LuaJIT engine, and you are using [Lua For Windows](http://code.google.com/p/luaforwindows/) on a Windows system, then you can replace the Lua engine of FlyWithLua. When you change the engine, you will loose the libraries included by LuaJIT (FFI and Bit).

> [!CAUTION]
> Following the steps below replaces FlyWithLua's Lua engine binary. Modifying core plugin binaries is **not supported** by the FlyWithLua developer team -- if you encounter problems after swapping the engine, revert to the official FlyWithLua build.

This has to be done:

1. Download [Lua For Windows](http://code.google.com/p/luaforwindows/) and run the Installer.
2. Delete the file `FlyWithLua\lua51.dll` in X-Plane's plugin folder.
3. Go into the subfolder `Lua\5.1\`, of your just installed Lua For Windows.
4. Copy the files `lua51.dll` and `lua5.1.dll` into `FlyWithLua`, replacing the old `lua51.dll`.
5. Copy all files you find inside the Lua For Windows folder `Lua\5.1\clibs` into the FlyWithLua subfolder `Modules`.

That's all. Now you are using the Lua interpreter provided by Lua For Windows, not the Just-In-Time compiler LuaJIT. If you don't have thousands of lines with Lua code, you will not "feel" the difference in execution speed. But you now access an enormous pool of usable libraries like [Lua Socket](http://w3.impa.br/ diego/software/luasocket/).

<!-- pagebreak -->

## 26. Credits
This plugin was made by Carsten Lynker (main developer, Windows code), [Snagar](http://www.snagar.org/) (early Macintosh and Linux code), William B. Good (Macintosh and Linux code) and Ingo Alm (lector and bughunter).

Starting with Carsten's great plugin the following developers helped create and improve FlyWithLua NG and NG+: Folke Will (initial implementation of floating windows and imgui), Alexander Zhirov (adding Luaxml and Luasocket to binary and adding the use of sol2), IanQ (added more floating windows methods), William R. Good (NG/NG+ maintenance, FMOD support, custom fonts, manual updates, and release management), Steven L. Goldberg (X-Plane 12 Panel Graphics rendering, `ImgWindow v2`, `ImGee`/`LuiGee`, `DynaXPLM`, native Developer Console and Macros Browser, script subfolders, SkunkCrafts Updater integration, and v2.9.0 modernization), and BK (`@RandomUser`) (Linux testing, XPLM 4xx API verification, and v2.9.0 feedback).

FlyWithLua uses source code from [HIDAPI](http://www.signal11.us/oss/hidapi/), created by Alan Ott, Signal 11 Software; from [The LuaJIT Project](http://luajit.org/), created by Mike Pall; and code snippets from Kein-Hong Man's [luahidapi](https://sites.google.com/site/rubblepiles/hardware-stuff).

FlyWithLua uses two library packages made by Gerald Franz, [LuaXML](http://viremo.eludi.net/LuaXML/index.html) and [proteaAudio](http://viremo.eludi.net/proteaAudio/proteaaudiolua.html).

Graphic design of the logo by Alexandre Nakonechnyj, Copyright © 1998 Lua.org *(For more information about license and design of Lua see [www.lua.org](https://www.lua.org).)*.

If you find a bug produced by the plugin, please email:

carsten.lynker@gmail.com

Happy landings!

---

## 27. License
Copyright (c) 2012 Carsten Lynker

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
<!-- pagebreak -->

## Appendix A: Legacy 2D OpenGL Drawing, Text, Bubbles & Global Input

> [!CAUTION]
> **Legacy Pre-XP11 2D APIs -- Prefer Chapter 4 (LuiGee) for New Scripts**<br/>
> The functions in this appendix are 2D-only screen-overlay hooks or global simulator-wide keyboard/mouse sniffers. None of them work in VR or popped-out OS windows, they cannot be moved, resized, or zoomed, and raw OpenGL/GLUT calls (`draw_string*()`, `glBegin_*()`) carry no guarantee of long-term platform support. *(In v2.9.0+, `bubble()`, `big_bubble()`, and `huge_bubble()` automatically upgrade to FlyWithLua's Panel-Graphics-safe ImGee 2D overlay on 2D monitors so existing scripts render cleanly without changes -- see A.2.11.)*<br/>
> **Use instead:** Build interactive, VR-ready windows with **LuiGee (`create_luigee_window()`)** or native ImGui (**Chapter 4**), and bind user keys or controller buttons with **`create_command()`** (Section 2.2.47).

### A.1 Legacy 2D Draw & Global Input Hooks

#### A.1.1 `do_every_draw( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every single draw.

Calculates a string of Lua code every single draw. Only inside this legacy drawing callback can you call the 2D screen-drawing functions in Sections A.2 and A.3. To save CPU time, automatic DataRef-to-variable syncing is disabled during a draw callback, so do not read or write DataRefs here. Can slow down the simulator significantly.

#### A.1.2 `do_on_keystroke( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every time the user presses or releases a key.

Intercepts raw keystroke events globally across the simulator. Prefer `create_command()` (Section 2.2.47) for new scripts. Lua provides these special variables (the last one is writable):

1. *VKEY* = An integer value representing the key pressed (not the ASCII value).
2. *CKEY* = The key as a single-character string.
3. *SHIFT_KEY* = Boolean state of the Shift key (`true` / `false`).
4. *OPTION_KEY* = Boolean state of the Option/Alt key (`true` / `false`).
5. *CONTROL_KEY* = Boolean state of the Control key (`true` / `false`).
6. *KEY_ACTION* = `"pressed"`, `"repeating"` (while held), or `"released"`.
7. *RESUME_KEY* = Boolean; setting it to `true` consumes the keystroke so X-Plane will not see it (default `false`).

#### A.1.3 `do_on_mouse_wheel( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every time the user moves the mouse wheel.

Intercepts mouse-wheel events globally across the simulator. Prefer ImGui / LuiGee window widgets (Chapter 4) for new scripts. Lua provides these special variables (the last one is writable):

1. *MOUSE_WHEEL_NUMBER* = Non-negative integer identifying which wheel moved (always `0` on most systems).
2. *MOUSE_WHEEL_CLICKS* = Positive or negative integer step count depending on wheel direction.
3. *RESUME_MOUSE_WHEEL* = Boolean; setting it to `true` consumes the wheel event so X-Plane will not see it (default `false`).

#### A.1.4 `do_on_mouse_click( "Lua code string" )`
1. *Lua code string* = A string containing Lua code you want to be calculated every time the user presses, holds, or releases the primary mouse button.

Intercepts primary mouse button clicks globally across the simulator. Prefer ImGui / LuiGee window widgets (Chapter 4) for new scripts. Lua provides these special variables (the last one is writable):

1. *MOUSE_STATUS* = `"down"`, `"drag"`, or `"up"`.
2. *RESUME_MOUSE_CLICK* = Boolean; setting it to `true` consumes the click so X-Plane will not see it (default `false`).

### A.2 Legacy 2D Screen-Overlay Text & Bubbles

#### A.2.1 `draw_string( x, y, "string" )`
1. *x* = Horizontal screen position starting from `0` on the left.
2. *y* = Vertical screen position starting from `0` at the bottom.
3. *string* = The string to draw onto the raw 2D screen in white (only valid inside `do_every_draw()`).

#### A.2.2 `draw_string( x, y, "string", "color" )`
Same as above, with named color `"white"`, `"black"`, `"grey"`, `"red"`, `"green"`, `"blue"`, `"yellow"`, `"magenta"`, or `"cyan"`.

#### A.2.3 `draw_string( x, y, "string", red, green, blue )`
Same as above, with custom RGB floats from `0.0` to `1.0`.

#### A.2.4 `draw_string_Helvetica_10( x, y, "string" )`
Draws text onto the raw 2D screen using the legacy GLUT bitmap font `GLUT_BITMAP_HELVETICA_10` inside `do_every_draw()`. Set color first via `glColor4f(red, green, blue, alpha)`.

#### A.2.5 `draw_string_Helvetica_12( x, y, "string" )`
Same as above, using `GLUT_BITMAP_HELVETICA_12`.

#### A.2.6 `draw_string_Helvetica_18( x, y, "string" )`
Same as above, using `GLUT_BITMAP_HELVETICA_18`.

#### A.2.7 `draw_string_Times_Roman_10( x, y, "string" )`
Same as above, using `GLUT_BITMAP_TIMES_ROMAN_10`.

#### A.2.8 `draw_string_Times_Roman_24( x, y, "string" )`
Same as above, using `GLUT_BITMAP_TIMES_ROMAN_24`.

#### A.2.9 `measure_string( "string" )`
Returns the width of `string` in screen pixels (float) using the proportional font of `draw_string()`.

#### A.2.10 `measure_string( "string", "font name" )`
Returns the width of `string` in screen pixels (integer) for GLUT font `Helvetica_10`, `Helvetica_12`, `Helvetica_18`, `Times_Roman_10`, or `Times_Roman_24`.

#### A.2.11 `height, width = bubble( x, y, "title", ... [, opts] )`
1. *x*, *y* = Screen coordinates (origin at bottom-left).
2. *title* = Header line drawn in a slightly larger font.
3. `...` = Optional text lines.
4. *opts* *(optional, v2.9.0+)* = Optional trailing options table for the modernized 2D overlay: `{ styled = true, accent = "#3b82f6", notch = true, alpha = 0.86, max_width = 560, clamp = true }`. Setting `styled = true` enables inline rich-text spans (`<b>`, `<i>`, `<code>`, `<kbd>`, `<badge>`, `<pill>`, `<dim>`, `<color=...>`); `accent` adds a left accent stripe and tinted border (named color like `"blue"` / `"green"` / `"amber"` / `"red"`, `"#RRGGBB"`, or `{ r, g, b [, a] }`).

Only works inside `do_every_draw()`. Returns the top `y` and right `x` screen pixel coordinates used by the bubble so consecutive calls can stack vertically (`y = bubble(20, y, ...)`). Examples: `QNH_helper.lua` and `bubble copilot.lua`.

> [!NOTE]
> **Modernized in FlyWithLua v2.9.0:** On 2D monitors, `bubble()`, `big_bubble()`, and `huge_bubble()` automatically render through FlyWithLua's Panel-Graphics-safe ImGee overlay (`ImgOverlayWindow`) with crisp anti-aliased fonts, translucent glass styling, and accurate X-Plane UI-scale alignment (100% / 150% / 200%) -- no changes needed to existing scripts. Calls inside plain OpenGL floating windows or VR sessions fall back cleanly to the original OpenGL path. For interactive or VR-ready status windows, use a compact **LuiGee `"widget"` window** (Chapter 4).

#### A.2.12 `height, width = big_bubble( x, y, "title", ... )`
Same as `bubble()`, with a larger typography tier.

#### A.2.13 `height, width = huge_bubble( x, y, "title", ... )`
Same as `bubble()`, with the largest typography tier.

### A.3 Legacy OpenGL Graphics Functions
*(Legacy 2D OpenGL -- retained for backwards compatibility with existing `do_every_draw()` scripts.)*

> [!CAUTION]
> **All OpenGL functions provided by FlyWithLua do not check their arguments!** This is a performance trade-off: passing `nil` or a non-number directly into OpenGL can crash or corrupt rendering.

| Function | Arguments | Purpose |
| :--- | :--- | :--- |
| `glBegin_POINTS()` | *(none)* | Begin drawing individual points |
| `glBegin_LINES()` | *(none)* | Begin drawing independent line segments (pairs of vertices) |
| `glBegin_LINE_STRIP()` | *(none)* | Begin drawing a connected polyline |
| `glBegin_LINE_LOOP()` | *(none)* | Begin drawing a closed polyline loop |
| `glBegin_POLYGON()` | *(none)* | Begin drawing a convex filled polygon |
| `glBegin_TRIANGLES()` | *(none)* | Begin drawing independent triangles (triples of vertices) |
| `glBegin_TRIANGLE_STRIP()` | *(none)* | Begin drawing a connected strip of triangles |
| `glBegin_TRIANGLE_FAN()` | *(none)* | Begin drawing a fan of triangles sharing the first vertex |
| `glBegin_QUADS()` | *(none)* | Begin drawing independent 4-vertex quads |
| `glBegin_QUAD_STRIP()` | *(none)* | Begin drawing a connected strip of quads |
| `glEnd()` | *(none)* | End the current `glBegin_*()` primitive block |
| `glVertex2f(x, y)` | `x, y` (numbers) | Emit a 2D vertex in bottom-left screen pixel coordinates |
| `glVertex3f(x, y, z)` | `x, y, z` (numbers) | Emit a 3D vertex (`z` must be `0` in 2D window draw state) |
| `glLineWidth(width)` | `width` (number) | Set line stroke width in pixels |
| `glColor3f(r, g, b)` | `r, g, b` (`0.0`..`1.0`) | Set active RGB draw color (opaque) |
| `glColor4f(r, g, b, a)` | `r, g, b, a` (`0.0`..`1.0`) | Set active RGBA draw color with alpha |
| `glRectf(x1, y1, x2, y2)` | `x1, y1, x2, y2` (numbers) | Draw a filled axis-aligned 2D rectangle |

> [!IMPORTANT]
> FlyWithLua draws during X-Plane's 2D window draw phase using bottom-left screen coordinates (`x` increases right, `y` increases up, `z = 0`). Do not mutate raw OpenGL states directly -- call [XPLMSetGraphicsState()](https://developer.x-plane.com/sdk/XPLMGraphics/) instead.

#### A.3.1 `XPLMSetGraphicsState(EnableFog, NumberTexUnits, EnableLighting, EnableAlphaTesting, EnableAlphaBlending, EnableDepthTesting, EnableDepthWriting)`
Sets the OpenGL graphics state. All arguments are integers, 1 is on, 0 is off.

FlyWithLua starts every drawing with

`XPLMSetGraphicsState(0,0,0,1,1,0,0)  -- set alpha testing and blending on`

The line above is executed before everything from `do_every_draw()` is done. But commands from other scripts may change the state, so you should always reset the state before you draw any 2D stuff.

<!-- pagebreak -->

## Appendix B: Legacy `graphics` Module
> [!NOTE]
> **Legacy 2D OpenGL Helper:** `require("graphics")` draws 2D lines, shapes, and gauges via OpenGL inside `do_every_draw()`. It remains supported for existing scripts; for new interactive windows and panels, see Chapter 4 (`ImGui & LuiGee Windows`).

If you start a script with a line like `require("graphics")`, you will be able to use all functions delivered by the graphics module.

### B.1 Functions of graphics module
The functions are:

#### B.1.1 `x_result, y_result = graphics.move_angle( x, y, angle, length )`
1. *x* = Horizontal position where your calculation starts (left begins with 0).
2. *y* = Vertical position where your calculation starts (bottom begins with 0).
3. *angle* = Angle to the point you are interested in. A value of 0 will point upwards, values go clockwise (90 is to the right, 180 is downwards, 270 is to the left).
4. *length* = The length of your (virtual) line in pixel.
5. *x_result* = The horizontal coordinate in screen pixel of the end point of your (virtual) line.
6. *y_result* = The vertical coordinate in screen pixel of the end point of your (virtual) line.

A helper function used by other graphics functions to do the calculations. You may not need this function directly.

#### B.1.2 `graphics.draw_line( x1, y1, x2, y2 )`
x1, y1 and x2, y2 are the screen coordinates of the start and end point of the line, you want to draw.

#### B.1.3 `graphics.draw_rectangle( x1, y1, x2, y2 )`
x1, y1 and x2, y2 are the screen coordinates of two opposite corner points of the rectangle, you want to draw.

#### B.1.4 `graphics.draw_triangle( x1, y1, x2, y2, x3, y3 )`
x1, y1 and x2, y2 and x3, y3 are the screen coordinates of the points of a triangle, you want to draw.

#### B.1.5 `graphics.set_color( red, green, blue, alpha )`
1. *red* = A float value from 0.0 to 1.0 choosing the red part of a RGB color.
2. *green* = A float value from 0.0 to 1.0 choosing the green part of a RGB color.
3. *blue* = A float value from 0.0 to 1.0 choosing the blue part of a RGB color.
4. *alpha* = The alpha value (transparency) of the color. An alpha value of 1.0 will draw only your stuff, a value of 0.0 makes it invisible. If the *alpha* arguments is missing, it will be set to 1.0.

#### B.1.6 `graphics.set_width( width )`
1. *width* = The line width you want to use from now on.

#### B.1.7 `graphics.draw_angle_line( x, y, angle, length, line width )`
1. *x* = Horizontal position where your line starts (left begins with 0).
2. *y* = Vertical position where your line starts (bottom begins with 0).
3. *angle* = Angle where to draw the line. A value of 0 will point upwards, values go clockwise (90 is to the right, 180 is downwards, 270 is to the left).
4. *length* = The length of your line in pixel.
5. *line width* = The width of the line (default is 1).

Draws a line from a given point with a given angle and length. Very useful for drawing round instruments.

#### B.1.8 `graphics.draw_angle_arrow( x, y, angle, length, arrowhead's length, line width )`
1. *x* = Horizontal position where your arrow starts (left begins with 0).
2. *y* = Vertical position where your arrow starts (bottom begins with 0).
3. *angle* = Angle where to draw the arrow. A value of 0 will point upwards, values go clockwise (90 is to the right, 180 is downwards, 270 is to the left).
4. *length* = The length of your arrow in pixel.
5. *arrowhead's length* = The length of the arrowhead in pixel. When the value is missing, 7.5 will be used.
6. *line width* = The width of the line (default is 1).

Draws an arrow from a given point with a given angle and length. Very useful for drawing round instruments. You can modify the design by choosing the width and the length of the arrowhead.

#### B.1.9 `graphics.draw_circle( x, y, radius, line width )`
If you leave the *line width* argument away, a line width of 1.0 will be used.

#### B.1.10 `graphics.draw_filled_circle( x, y, radius )`
Draws a circle filled with the actual color.

#### B.1.11 `graphics.draw_arc_line( x, y, start angle, end angle, radius, line width )`
Draws an arc line but without direct internal lines going to the center position defined by a start and an end angle. If you leave the *line width* argument away, a line width of 1.0 will be used.

#### B.1.12 `graphics.draw_arc( x, y, start angle, end angle, radius, line width )`
Draws an arc defined by a start and an end angle. If you leave the *line width* argument away, a line width of 1.0 will be used.

#### B.1.13 `graphics.draw_filled_arc( x, y, start angle, end angle, radius )`
Draws an arc defined by a start and an end angle. The arc is filled with the actual color.

#### B.1.14 `graphics.draw_tick_mark( x, y, angle, radius, length, width )`
Draws a tick mark to the inner side of a given circle (by x, y, radius). The position of the tick mark has to be set as an angle.

You can change the design of the inner tick mark line by setting it's length and width. If you leave the parameters away, the default length is 10.0 and the default width is 1.0.

This will only draw the tick mark, not the circle. So you can use it for circles and arcs.

#### B.1.15 `graphics.draw_outer_tracer( x, y, angle, radius, size )`
Draws an outer tracer (a little triangle) to a given circle (by x, y, radius). The position of the tracer has to be set as an angle.

You can change the design of the tracer by setting it's size. If you leave the size parameter away, the default size of 7.5 will be used.

This will only draw the tracer, not the circle. So you can use it for circles and arcs.

#### B.1.16 `graphics.draw_inner_tracer( x, y, angle, radius, size )`
The same as before, but the little triangle will be placed inside the circle.

<!-- pagebreak -->

## Appendix C: Legacy `HUD` Module
> [!NOTE]
> **Legacy 2D OpenGL Overlay Helper:** `require("HUD")` is a 2013 helper built on `graphics.lua` and `do_every_draw()` (it does **not** use ImGui or VR floating windows). It remains bundled for backwards compatibility; for new clickable cockpit overlays and panels, use **LuiGee** or **ImGui** windows in Chapter 4.

### C.1 An Interactive HUD
Normally X-Plane has a forward view with HUD but all HUD elements are unchangeable given by X-Plane, and they are not interactive. Since FlyWithLua 2.2 you can react on mouse clicks and mouse wheel movement. So we made a little demo how to use it by creating the HUD module.

The module allows to define multiples "HUDs". A HUD, as defined by the module, is a rectangle area of the screen containing elements, who are rectangle areas as well.

---

### C.2 An Example
Let's start with an example.
<!-- vspace-ui: 8 -->
```lua
require "HUD"

HUD.begin_HUD(100, 200, 80, 45, "MyExample")

HUD.create_element("caption", 0, 30, 80, 15)
HUD.draw_string(12, 3, 10, "Hello World!")

HUD.end_HUD()
```
<!-- vspace-ui: 8 -->
Create a Lua script file with these code and execute it. Now change the view to forward with HUD and you will see your result.

Seeing "Hello World!" isn't really cool for pilots, so we modify the script a little bit.
<!-- vspace-ui: 8 -->
```lua
require "HUD"

dataref("QNH_Pilot", "sim/cockpit2/gauges/actuators/barometer_setting_in_hg_pilot", "writable")

HUD.begin_HUD(100, 200, 80, 45, "MyExample")

HUD.create_element("caption", 0, 30, 80, 15)
HUD.draw_string(12, 3, 10, "Hello World!")

HUD.create_element("baro", 0, 0, 80, 30)
HUD.draw_string(12, 20, 10, "BARO")
HUD.draw_fstring(12, 3, 18, "%2.2f", "QNH_Pilot")

HUD.end_HUD()
```
<!-- vspace-ui: 8 -->
Okay, this is a little more useful to pilots. We can see the barometer setting of the pilot's altimeter.

The first lines of code are loading the module "HUD" and define a DataRef variable `QNH_Pilot`. Then line no. 5 starts creating a HUD container. The parameters are x, y, width, hight and an unique name of the HUD container (useful to debug the code). The screen coordinates x and y are from the bottom left corner of the screen. If you want them relative to the right or upper border of the screen use negative values.

The parameters of the next function are relative to the HUD container. So `0, 30, 80, 15` meens a screen area from 100/230 to 180/245, as this is 0/30 to 80/45 inside the HUD container.

> [!NOTE]
> Elements in the legacy `HUD` module are always defined by their **lower-left corner**, and areas are specified by adding **width and height** (not an upper-right corner).

The same in line 8, the parameters `12, 20` points to 112/233 on the screen, as all sub-elements are relative to there "mother" element or container.

This is a big advantage, as you can move the whole container or element, just by changing one pair of parameters. All lower elements will follow there parents.

The function `draw_fstring()` allows us to format the output. The fourth parameter must be a string, not an expression! If you forget the brackets around `QNH_Pilot`, your code won't work.

To make it even more useful, we will now add some interaction.
<!-- vspace-ui: 8 -->
```lua
require "HUD"

dataref("QNH_Pilot", "sim/cockpit2/gauges/actuators/barometer_setting_in_hg_pilot", "writable")

HUD.begin_HUD(-81, -200, 80, 45, "MyExample")

HUD.create_element("caption", 0, 30, 80, 15)
HUD.draw_string(12, 3, 10, "set to STD")
HUD.create_click_action(0, 0, 80, 15, "QNH_Pilot = 29.92")

HUD.create_element("baro", 0, 0, 80, 30, 0, 0, 0, 0)
HUD.draw_string(12, 20, 10, "BARO")
HUD.draw_fstring(12, 3, 18, "%2.2f", "QNH_Pilot")

HUD.end_HUD()
```
<!-- vspace-ui: 8 -->
The first change is that we are now positioned from the upper right of the screen (see line no. 5).

An element is made with a border around it. You can give the color values red, green, blue and alpha. By making alpha 0 (zero), the border will be invisible (see line no. 11).

The most important change is in line no. 9. We define an action, when the user (pilot) clicks inside the element. The action itself must be given as a string, not as an expression.

But we are not limited to mouse clicks. We can also react on mouse wheel movements. Let's modify the code once again.
<!-- vspace-ui: 8 -->
```lua
require "HUD"

dataref("QNH_Pilot", "sim/cockpit2/gauges/actuators/barometer_setting_in_hg_pilot", "writable")

HUD.begin_HUD(-81, -200, 80, 45, "MyExample")

HUD.create_element("caption", 0, 30, 80, 15)
HUD.draw_string(12, 3, 10, "set to STD")
HUD.create_click_action(0, 0, 80, 15, "QNH_Pilot = 29.92")

HUD.create_element("baro", 0, 0, 80, 30, 0, 0, 0, 0)
HUD.draw_string(12, 20, 10, "BARO")
HUD.draw_fstring(12, 3, 18, "%2.2f", "QNH_Pilot")
HUD.create_wheel_action(0, 0, 80, 30, "QNH_Pilot = QNH_Pilot + MOUSE_WHEEL_CLICKS / 100")

HUD.end_HUD()
```
<!-- vspace-ui: 8 -->
One more line of code adds a lot of additional fun. In line no. 14 we create a reaction on mouse wheel movement. The variable `MOUSE_WHEEL_CLICKS` is a read-only FlyWithLua predefined variable. It's value is positive or negative depending on the direction of the movement.

Now we make the last modification of the example.
<!-- vspace-ui: 8 -->
```lua
require "HUD"

dataref("QNH_Pilot", "sim/cockpit2/gauges/actuators/barometer_setting_in_hg_pilot", "writable")
dataref("GPU", "sim/cockpit/electrical/gpu_on", "writable")

HUD.begin_HUD(-81, -200, 80, 45, "MyExample")

HUD.create_element("caption", 0, 30, 80, 15)
HUD.draw_string(12, 3, 10, "set to STD")
HUD.create_click_action(0, 0, 80, 15, "QNH_Pilot = 29.92")

HUD.create_element("baro", 0, 0, 80, 30, 0, 0, 0, 0)
HUD.draw_string(12, 20, 10, "BARO")
HUD.draw_fstring(12, 3, 18, "%2.2f", "QNH_Pilot")
HUD.create_wheel_action(0, 0, 80, 30, "QNH_Pilot = QNH_Pilot + MOUSE_WHEEL_CLICKS / 100")

HUD.end_HUD()

HUD.begin_HUD(100, 1, 30, 12, "GPU", "always")
HUD.create_element("GPU", 0, 0, 30, 12)
HUD.draw_string(4, 2, 10, "GPU")
HUD.create_backlight_indicator( 0, 0, 30, 12, "GPU == 1", 0, 1, 0, 0.5)
HUD.create_click_switch(0, 0, 30, 12, "GPU", 0, 1)
HUD.end_HUD()
```
<!-- vspace-ui: 8 -->
Lines 19 to 24 define another HUD container. The additional container is defined as `"always"`, so it will appear if the mouse hovers over it, no matter of the view mode.

You can find the example files `HUD module example.lua` and `HUD module test.lua` in the `Scripts (disabled)/Legacy_OpenGL/` folder.

---

### C.3 Functions from HUD module

#### C.3.1 `HUD.begin_HUD( x, y, width, hight, "name", "always" )`
1. *x* = Horizontal position of the HUD container's lower left corner. Use negative value to get relative to the right screen border.
2. *y* = Vertical position of the HUD container's lower left corner. Use negative value to get relative to the upper screen border.
3. *width* = The width in pixel.
4. *hight* = The hight in pixel.
5. *name* = The name of the container. A string for debugging only.
6. *"always"* = If this optional string is given as the last parameter, the container will always be visible if the mouse hovers over it. Otherwise it will be visible in forward with HUD view mode only.

This starts the description of a container. A must use function, or you will never see something on your screen.

#### C.3.2 `HUD.end_HUD( )`
This ends the description of a container, generates a Lua script file and executes this file. This can be followed by the next container, as long as the container names are different.

#### C.3.3 `HUD.create_element( "name", x, y, width, hight, red, green, blue, alpha )`
1. *name* = The name of the element. A string for debugging only.
2. *x* = Horizontal position of the element relative to it's container. Negative values are not allowed.
3. *y* = Vertical position of the element relative to it's container. Negative values are not allowed.
4. *width* = The width in pixel.
5. *hight* = The hight in pixel.
6. *red, green, blue, alpha* = OpenGL color code of the border around the element. All values are floating point numbers from 0.0 (zero) to 1.0 (one).

Creates an element. Elements can contain strings, colored indicators and actions. There is no `HUD.end_element()` function. Just start the next element or close the HUD description.

#### C.3.4 `HUD.draw_string( x, y, fontsize, "string", red, green, blue, alpha )`
1. *x* = Horizontal position of the string relative to it's element.
2. *y* = Vertical position of the string relative to it's element.
3. *fontsize* = The size of the font. Value can be 8, 10, 12 or 18.
4. *"string"* = The string to be printed.
5. *red, green, blue, alpha* = OpenGL color code of the border around the element. All values are floating point numbers from 0.0 (zero) to 1.0 (one).

This will draw a string inside the element. Keep in mind that all coordinates are relative to the parent. The string will be printed directly onto the screen without any evaluation.

#### C.3.5 `HUD.draw_fstring( x, y, fontsize, "format", "expression", red, green, blue, alpha )`
1. *x* = Horizontal position of the string relative to it's element.
2. *y* = Vertical position of the string relative to it's element.
3. *fontsize* = The size of the font. Value can be 8, 10, 12 or 18.
4. *"format"* = The format string, as used by Lua's string.format() function.
5. *"expression"* = A string to be evaluated to get the values for the format string.
6. *red, green, blue, alpha* = OpenGL color code of the border around the element. All values are floating point numbers from 0.0 (zero) to 1.0 (one).

If you want to print variable values, use the `HUD.draw_fstring()` function. The output can be well formatted, as known from the string.format() function in pure Lua.

#### C.3.6 `HUD.create_backlight_indicator( x, y, width, hight, "condition", red, green, blue, alpha )`
1. *x* = Horizontal position of the area relative to the element.
2. *y* = Vertical position of the area relative to the element.
3. *width* = The width in pixel.
4. *hight* = The hight in pixel.
5. *"condition"* = A string containing a Lua expression that can be evaluated as `true` or `false`.
6. *red, green, blue, alpha* = OpenGL color code of the background. All values are floating point numbers from 0.0 (zero) to 1.0 (one).

If the expression results into `true`, the area will be filled with the given color.

#### C.3.7 `HUD.create_click_action( x, y, width, hight, "action" )`
1. *x* = Horizontal position of the click-sensitive area relative to the element.
2. *y* = Vertical position of the click-sensitive area relative to the element.
3. *width* = The width in pixel.
4. *hight* = The hight in pixel.
5. *"action"* = A string containing the Lua code to be executed when the user clicks into the sensitive area.

If the user clicks into the sensitive area, the action will be done. This will always resume the click.

#### C.3.8 `HUD.create_click_switch( x, y, width, hight, "variable", value, alternative value )`
1. *x* = Horizontal position of the click-sensitive area relative to the element.
2. *y* = Vertical position of the click-sensitive area relative to the element.
3. *width* = The width in pixel.
4. *hight* = The hight in pixel.
5. *"variable"* = The Lua variable to be set.
6. *value* = The value to be set.
7. *alternative value* = The alternative value.

If the user clicks into the sensitive area, the variable will be set to the value. But if it contains the value, it will be set to the alternative value.

#### C.3.9 `HUD.create_wheel_action( x, y, width, hight, "action" )`
1. *x* = Horizontal position of the sensitive area relative to the element.
2. *y* = Vertical position of the sensitive area relative to the element.
3. *width* = The width in pixel.
4. *hight* = The hight in pixel.
5. *"action"* = A string containing the Lua code to be executed when the user moves the mouse wheel inside the sensitive area.

If the user moves the mouse wheel while the mouse pointer is inside the sensitive area, the action will be done. This will always resume the wheel movement.

You can use the predefined variable `MOUSE_WHEEL_CLICKS` to define the action. The variable is positive or negative depending on the direction of the wheel movement. It's value depends on the operation system, on Windows you will get little integer steps.

<!-- pagebreak -->

## Appendix D: Legacy Plain Floating Windows (No ImGui)
> [!NOTE]
> **Plain Floating Windows (No ImGui):** This chapter covers raw X-Plane floating windows (`float_wnd_create(..., false)`) where you draw manually with OpenGL or `graphics.lua`. For modern interactive UI windows, see **Chapter 4** (`float_wnd_create(..., true)` for native DIY ImGui, or `create_luigee_window()` for turnkey managed LuiGee windows).

Starting with version 2.7.0 NG we have floating windows that can be in 2d, popped out or in VR. They are X-Plane 11 Window API style windows that can be created with Lua. There are examples of these kind of windows in the "Scripts (disabled)" folder and are prefaced with "floating_wnd_".

### D.1 demo_floating_wnd = float_wnd_create(800,450,1,false)
This is how you create a floating windows in lua.

"demo_floating_wnd" is the name of the handle of the window that is created.

The first two parameters specify the size of the window in boxels. Boxels are scalable pixels. If the UI scale is set to 100% in the settings, a boxel equals a pixel. However, if the user sets the UI scale to more than 100%, a boxel will be scaled to span multiple pixels.

The third parameter specifies the window decoration. The following decorations are possible:

- **0:** "X-Plane will draw no decoration for your window, and apply no automatic click handlers. The window will not stop clicks from passing through its bounds. This is suitable for 'windows' which request, say, the full screen bounds, then only draw in a small portion of the available area."
- **1:** "The default decoration for 'native' windows, like the map. Provides a solid background, as well as click handlers for resizing and dragging the window."
- **2:** "X-Plane will draw no decoration for your window, nor will it provide resize handlers for your window edges, but it will stop clicks from passing through your window's bounds."
- **3:** "Like 2, but with resizing; X-Plane will draw no decoration for your window, but it will stop clicks from passing through your window's bounds, and provide automatic mouse handlers for resizing."

The last parameter configures whether you want to use imgui for the floating window.

The return value is a handle to the window that can be used to configure additional things.

### D.2 float_wnd_set_title(demo_floating_wnd, "floating window Demo")
This function sets the title of the window if it has a decoration.

The first parameter must be a handle to the window previously created with the float_wind_create.

The second parameter is the title of the window.

### D.3 float_wnd_set_position(demo_floating_wnd, 775, 650)
This function sets the initial position of the window.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second and third parameters set the initial position of the window.

### D.4 float_wnd_set_ondraw(demo_floating_wnd, "on_draw_floating_window")
This function sets the name of the ondraw function.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second parameter sets the name of the ondraw function.

### D.5 float_wnd_set_onclick(demo_floating_wnd, "on_click_floating_window")
This function sets the name of the onclick function.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second parameter sets the name of the onclick function.

### D.6 float_wnd_set_onclose(demo_floating_wnd, "on_close_floating_window")
This function sets the name of the onclose function.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second parameter sets the name of the onclose function.

### D.7 xplm_wnd = float_wnd_get_xplm_handle(demo_floating_wnd)
This function gets the xplm handle of the window created above to be used with ffi.

"xplm_wnd" is the name of the xplm handle of the window that was created.

The first parameter must be a handle to a window previously created with float_wnd_create.

### D.8 function on_draw_floating_window(demo_floating_wnd, x3, y3)
The first parameter must be a handle to a window previously created with float_wnd_create.

x and y are the origin of the window, i.e. the lower left

x increases to the right, y increases to the top

### D.9 function on_click_floating_window(demo_floating_wnd, x3, y3)
The first parameter must be a handle to a window previously created with float_wnd_create.

x and y are relative from the origin of the window, i.e. the lower left

### D.10 function on_close_floating_window(demo_floating_wnd)
When on_close it called, it is illegal to do anything with the wnd variable.

It is also not allowed to create new windows in on_close!

The first parameter must be a handle to a window previously created with float_wnd_create.

### D.11 is_popped = float_wnd_is_popped(fwl_wnd)
"is_popped" is the name of the boolean to know if the created window is popped out.

The parameter must be a handle to a window previously created with float_wnd_create.

### D.12 is_visible = float_wnd_get_visible(fwl_wnd)
"is_visable" is the name of the boolean to know if the created window is visable.

The parameter must be a handle to a window previously created with float_wnd_create.

### D.13 is_front = float_wnd_is_front(fwl_wnd)
"is_front" is the name of the boolean to know if the created window is in front.

The parameter must be a handle to a window previously created with float_wnd_create.

### D.14 is_vr = float_wnd_is_vr(fwl_wnd)
"is_vr" is the name of the boolean to know if the created window is in vr.

The parameter must be a handle to a window previously created with float_wnd_create.

### D.15 function float_wnd_bring_to_front(fwl_wnd)
The function brings the created window to the front.

The parameter must be a handle to a window previously created with float_wnd_create.

### D.16 function float_wnd_set_resizing_limits(fwl_wnd, minWidth, minHeight, maxWidth, maxHeight)
The function sets the resizing limits for the created window.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second parameter sets the  minimum width for the created window.

The third parameter sets the  minimum height for the created window.

The forth parameter sets the maximum width for the created window.

The fifth paramter sets the maximum height for the created window.

### D.17 function float_wnd_set_positioning_mode(fwl_wnd, 1, -1)
This function sets the positioning mode of the created window.

The first parameter must be a handle to a window previously created with float_wnd_create.

The second parameter sets the policy for how X-Plane will position the created window. Here are the available values for the policy:

| Constant | Value |
| :--- | :--- |
| `xplm_WindowPositionFree` | `0` |
| `xplm_WindowCenterOnMonitor` | `1` |
| `xplm_WindowFullScreenOnMonitor` | `2` |
| `xplm_WindowFullScreenOnAllMonitors` | `3` |
| `xplm_WindowPopOut` | `4` |
| `xplm_WindowVR` | `5` |

The third parameter is the monitor index.

### D.18 function float_wnd_set_gravity(fwl_wnd, gLeft, gTop, gRight, gBottom)
A window's "gravity" controls how the window shifts as the whole X-Plane window resizes. A gravity of 1 means the window maintains its positioning relative to the right or top edges, 0 the left/bottom, and 0.5 keeps it centered.

Default gravity is (0, 1, 0, 1), meaning your window will maintain its position relative to the top left and will not change size as its containing window grows.

If you wanted, say, a window that sticks to the top of the screen (with a constant height), but which grows to take the full width of the window, you would pass (0, 1, 1, 1). Because your left and right edges would maintain their positioning relative to their respective edges of the screen, the whole width of your window would change with the X-Plane window.

Only applies to modern windows. (Windows created using the deprecated XPLMCreateWindow(), or windows compiled against a pre-XPLM300 version of the SDK will simply get the default gravity.)

The first parameter must be a handle to a window previously created with float_wnd_create.

The remaining parameters follow the discription above.

### D.19 function float_wnd_set_geometry(fwl_wnd, nLeft, nTop, nRight, nBottom)
This routine allows you to set the position and size of a normal 2d window.

*for floating window, equivalent to - void XPLMSetWindowGeometry(XPLMWindowID inWindowID, int inLeft, int inTop, int inRight, int inBottom))*

The units and coordinate system match those of XPLMGetWindowGeometry(). That is, modern windows use global desktop boxel coordinates, while legacy windows use pixels relative to the main X-Plane display.

Note that this only applies to "floating" windows (that is, windows that are drawn within the X-Plane simulation windows, rather than being "popped out" into their own first-class operating system windows). To set the position of windows whose positioning mode is xplm_WindowPopOut, you'll need to instead use XPLMSetWindowGeometryOS().

The first parameter must be a handle to a window previously created with float_wnd_create.

The remaining parameters set position and size of the created window.

### D.20 function float_wnd_set_geometry(fwl_wnd, pLeft, pTop, pRight, pBottom)
This routine allows you to set the position and size of a poped out or OS 2d window.

*for OS window, equivalent to       - void XPLMSetWindowGeometryOS(XPLMWindowID inWindowID, int inLeft, int inTop, int inRight, int inBottom)*

This routine allows you to set the position and size, in operating system pixel coordinates, of a popped out window (that is, a window whose positioning mode is xplm_WindowPopOut, which exists outside the X-Plane simulation window, in its own first-class operating system window).

Note that you are responsible for ensuring both that your window is popped out (using XPLMWindowIsPoppedOut()) and that a monitor really exists at the OS coordinates you provide (using XPLMGetAllMonitorBoundsOS()).

The first parameter must be a handle to a window previously created with float_wnd_create.

The remaining parameters set position and size of the created window.

### D.21 function float_wnd_set_geometry(fwl_wnd, vrWidth, vrHeight)
This routine allows you to set the size of a VR window.

*for VR window, equivalent to       - void XPLMSetWindowGeometryVR(XPLMWindowID inWindowID, int widthBoxels, int heightBoxels)*

This routine allows you to set the size, in boxels, of a window in VR (that is, a window whose positioning mode is xplm_WindowVR).

Note that you are responsible for ensuring your window is in VR (using XPLMWindowIsInVR()).

The first parameter must be a handle to a window previously created with float_wnd_create.

The remaining parameters sets the size of the created window increasing or decreasing from a centered position.

### D.22 nwinLeft, nwinTop, nwinRight, nwinBottom = float_wnd_get_geometry(fwl_wnd)
This routine returns the position and size of a normal 2d window. The units and coordinate system vary depending on the type of window you have.

*for floating window, equivalent to - void XPLMGetWindowGeometry(XPLMWindowID inWindowID, int * outLeft, int * outTop, int * outRight, int * outBottom)*

If this is a legacy window (one compiled against a pre-XPLM300 version of the SDK, or an XPLM300 window that was not created using XPLMCreateWindowEx()), the units are pixels relative to the main X-Plane display.

If, on the other hand, this is a new X-Plane 11-style window (compiled against the XPLM300 SDK and created using XPLMCreateWindowEx()), the units are global desktop boxels.

Pass NULL to not receive any paramter.

"nwinLeft" Name of variable for the left side of the created window.

"nwinTop" Name of variable for the top of the created window.

"nwinRight" Name of variable for the right side of the created window.

"nwinBottom" Name of variable for the bottom of the created window.

The first parameter must be a handle to a window previously created with float_wnd_create.

### D.23 pwinLeft, pwinTop, pwinRight, pwinBottom = float_wnd_get_geometry(fwl_wnd)
This routine returns the position and size of a poped out or OS window. The units and coordinate system vary depending on the type of window you have.

* for OS window, equivalent to       - void XPLMGetWindowGeometryOS(XPLMWindowID inWindowID, int * outLeft, int * outTop, int * outRight, int * outBottom)*

This routine allows you to set the position and size, in operating system pixel coordinates, of a popped out window (that is, a window whose positioning mode is xplm_WindowPopOut, which exists outside the X-Plane simulation window, in its own first-class operating system window).

Note that you are responsible for ensuring both that your window is popped out (using XPLMWindowIsPoppedOut()) and that a monitor really exists at the OS coordinates you provide (using XPLMGetAllMonitorBoundsOS()).

"pwinLeft" Name of variable for the left side of the created window.

"pwinTop" Name of variable for the top of the created window.

"pwinRight" Name of variable for the right side of the created window.

"pwinBottom" Name of variable for the bottom of the created window.

The first parameter must be a handle to a window previously created with float_wnd_create.

### D.24 vrwinWidth, vrwinHeight = float_wnd_get_geometry(fwl_wnd)
This routine returns the size of a VR window.

* for VR window, equivalent to       - void XPLMGetWindowGeometryVR(XPLMWindowID inWindowID, int * outWidthBoxels, int * outHeightBoxels)*

Returns the width and height, in boxels, of a window in VR. Note that you are responsible for ensuring your window is in VR (using XPLMWindowIsInVR()).

"vrWidth" Name of variable to set vr width of the created window.

"vrHeight" Name of variable to set vr height of the created window.

The first parameter must be a handle to a window previously created with float_wnd_create.

### D.25 msgx, msgy = XPLMGetMouseLocationGlobal()
Returns the current mouse location in global desktop boxels. Unlike XPLMGetMouseLocation(), the bottom left of the main X-Plane window is not guaranteed to be (0, 0) -- instead, the origin is the lower left of the entire global desktop space. In addition, this routine gives the real mouse location when the mouse goes to X-Plane windows other than the primary display. Thus, it can be used with both pop-out windows and secondary monitors.

This is the mouse location function to use with modern windows (i.e., those created by XPLMCreateWindowEx()).

Pass NULL to not receive info about either parameter.

"msgx" Name of variable to get global x mouse location of the created window.

"msgy" Name of variable to get global y mouse location of the created window.

### D.26 ssWidth, ssHeight = XPLMGetScreenSize()
This routine returns the size of the main X-Plane OpenGL window in pixels. This number can be used to get a rough idea of the amount of detail the user will be able to see when drawing in 3-d.

"ssWidth" Name of variable to get screen size width.

"ssHeight" Name of variable to get screen size height.

### D.27 bLeft, bTop, bRight, bBottom = XPLMGetScreenBoundsGlobal()
This routine returns the bounds of the "global" X-Plane desktop, in boxels. Unlike the non-global version XPLMGetScreenSize(), this is multi-monitor aware. There are three primary consequences of multimonitor awareness.

First, if the user is running X-Plane in full-screen on two or more monitors (typically configured using one full-screen window per monitor), the global desktop will be sized to include all X-Plane windows.

Second, the origin of the screen coordinates is not guaranteed to be (0, 0). Suppose the user has two displays side-by-side, both running at 1080p. Suppose further that they've configured their OS to make the left display their "primary" monitor, and that X-Plane is running in full-screen on their right monitor only. In this case, the global desktop bounds would be the rectangle from (1920, 0) to (3840, 1080). If the user later asked X-Plane to draw on their primary monitor as well, the bounds would change to (0, 0) to (3840, 1080).

Finally, if the usable area of the virtual desktop is not a perfect rectangle (for instance, because the monitors have different resolutions or because one monitor is configured in the operating system to be above and to the right of the other), the global desktop will include any wasted space. Thus, if you have two 1080p monitors, and monitor 2 is configured to have its bottom left touch monitor 1's upper right, your global desktop area would be the rectangle from (0, 0) to (3840, 2160).

Note that popped-out windows (windows drawn in their own operating system windows, rather than "floating" within X-Plane) are not included in these bounds.

"bLeft" Name of variable for the left bounds of the "global" X-Plane desktop, in boxels.

"bTop" Name of variable for the top bounds of the "global" X-Plane desktop, in boxels.

"bRight" Name of variable for the right bounds of the "global" X-Plane desktop, in boxels.

"bBottom" Name of variable for the bottom bounds of the "global" X-Plane desktop, in boxels.

### D.28 tOS = XPLMGetAllMonitorBoundsOS()
This routine immediately calls you back with the bounds (in pixels) of each monitor within the operating system's global desktop space. Note that unlike XPLMGetAllMonitorBoundsGlobal(), this may include monitors that have no X-Plane window on them.

Note that this function's monitor indices match those provided by XPLMGetAllMonitorBoundsGlobal(), but the coordinates are different (since the X-Plane global desktop may not match the operating system's global desktop, and one X-Plane boxel may be larger than one pixel).

This function returns the following values in a lua multi-dimensional table (an element for each monitor):

```c
int MonitorIndex;
int inLeft;
int inTop;
int inRight;
int inBottom;
```

To access the values in FWL, use the following format: tOS[x].yyyy, where x = monitor number, and yyyy is table member.

Example for monitor 1: tOS[1].inLeft; tOS[1].inBottom; monitor 2: tOS[2].inLeft; tOS[2].inBottom

### D.29 tGB = XPLMGetAllMonitorBoundsGlobal()
This routine immediately calls you back with the bounds (in boxels) of each full-screen X-Plane window within the X-Plane global desktop space. Note that if a monitor is *not* covered by an X-Plane window, you cannot get its bounds this way. Likewise, monitors with only an X-Plane window (not in full-screen mode) will not be included.

If X-Plane is running in full-screen and your monitors are of the same size and configured contiguously in the OS, then the combined global bounds of all full-screen monitors will match the total global desktop bounds, as returned by XPLMGetScreenBoundsGlobal(). (Of course, if X-Plane is running in windowed mode, this will not be the case. Likewise, if you have differently sized monitors, the global desktop space will include wasted space.)

Note that this function's monitor indices match those provided by XPLMGetAllMonitorBoundsOS(), but the coordinates are different (since the X-Plane global desktop may not match the operating system's global desktop, and one X-Plane boxel may be larger than one pixel due to 150% or 200% scaling).

This function returns the following values in a lua multi-dimensional table (an element for each monitor):

```c
int MonitorIndex;
int inLeft;
int inTop;
int inRight;
int inBottom;
```

To access the values in FWL, use the following format: tOS[x].yyyy, where x = monitor number, and yyyy is table member.

Example for monitor 1: tOS[1].inLeft; tOS[1].inBottom; monitor 2: tOS[2].inLeft; tOS[2].inBottom

