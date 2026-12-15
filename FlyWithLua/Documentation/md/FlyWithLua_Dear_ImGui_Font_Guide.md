<!-- NOTE: This Markdown (.md) file is the source document used by FlyWithLua's built-in in-sim documentation viewer and PDF generator. -->
<!-- For standalone reading outside X-Plane, please open the formatted PDF version at FlyWithLua/Documentation/Guides/FlyWithLua_Dear_ImGui_Font_Guide.pdf instead. -->
<!-- doc-style-pdf: preset=manual -->
<!-- doc-style-ui: h1-scale=1.28 h2-scale=1.15 h3-scale=1.04 h4-scale=1.00 -->

# FlyWithLua Dear ImGui Font Guide

**FlyWithLua 2.9.0+ -- ImgWindow v2.7.0 -- Dear ImGui 1.92.8**  
*A Developer & User Guide to Scalable Fonts, Custom Typefaces, and the Named Font Registry*

> **December 2026**  
> **Authors:** William Good & Steven L. Goldberg (`@slgoldberg`), with help from Google Gemini  
> **Target Release:** FlyWithLua 2.9.0+ (Built against Dear ImGui 1.92.8 & ImgWindow v2.7.0)

---

FlyWithLua provides powerful support for **Dear ImGui** floating windows. Starting with FlyWithLua 2.8.18, script authors have access to high-resolution scalable TrueType (`.ttf`) and OpenType (`.otf`) fonts, a modern **Named Font Registry**, and live mid-flight font reloading.

This guide explains both the **Modern Named Font Registry** (recommended for new scripts) and the **Legacy Slot System** (preserved for 100% backward compatibility).

---

## 1. Quick Comparison

| Feature | Legacy Slot System | Modern Named Font Registry |
| :--- | :--- | :--- |
| **Syntax** | <nobr>`imgui_push_font(1..9)`</nobr> | <nobr>`imgui.PushFont("Roboto-Regular-16")`</nobr> |
| **Font Identification** | Arbitrary integer slot (1-9) | Human-readable string or alias |
| **Adding New Fonts** | Replaces slots 1-9 via INI | Drop into folder or add `Font.<Alias>` in INI |
| **Dynamic Sizing** | Fixed to 3 predefined INI sizes | Any size at runtime: <nobr>`imgui.PushFont("Roboto-Regular", 24)`</nobr> |
| **Missing Font Handling** | Silently ignored (crashes on `PopFont`) | Warns & falls back to rescaled default font |
| **Reloading Fonts** | Requires full sim or plugin reload | **Live mid-flight reload** via FlyWithLua menu |
| **Pop Function** | <nobr>`imgui.PopFont()`</nobr> | <nobr>`imgui.PopFont()`</nobr>, <nobr>`imgui.pop_font()`</nobr>, or <nobr>`imgui_pop_font()`</nobr> |

---

## 2. The Modern Named Font Registry (Recommended)

### 2.1 Using Named Fonts in Lua
To format text with a specific font weight and size, wrap your text calls between `imgui.PushFont()` and `imgui.PopFont()`:

```lua
-- Standard syntax (matching Dear ImGui):
imgui.PushFont("Roboto-Medium-20")
imgui.TextUnformatted("Cockpit Checklist")
imgui.PopFont()

-- Standard body text:
imgui.PushFont("Roboto-Regular-16")
imgui.TextUnformatted("All systems normal.")
imgui.PopFont()
```

> [!NOTE]
> FlyWithLua supports all common casing styles interchangeably:
> - `imgui.PushFont(...)` / `imgui.PopFont()` (PascalCase, standard Dear ImGui)
> - `imgui.push_font(...)` / `imgui.pop_font()` (snake_case, FlyWithLua convention)
> - `imgui_push_font(...)` / `imgui_pop_font()` (global legacy alias)

---

### 2.2 Standard Bundled Fonts & Built-In Defaults
FlyWithLua includes high-quality TrueType fonts pre-baked into the shared font atlas:

| Font Name / Alias | Style | Default Baked Sizes |
| :--- | :--- | :--- |
| `"Roboto-Light"` | Light / Clean (Proportional) | `13px`, `16px`, `20px` (e.g. `"Roboto-Light-13"`) |
| `"Roboto-Regular"` | Standard Regular (Proportional) | `13px`, `16px`, `20px` (e.g. `"Roboto-Regular-16"`) |
| `"Roboto-Medium"` | Semi-Bold / Header (Proportional) | `13px`, `16px`, `20px` (e.g. `"Roboto-Medium-20"`) |
| `"Roboto-Italic"` | Italic / Emphasis (Proportional) | `13px`, `16px`, `20px` (e.g. `"Roboto-Italic-16"`) |
| `"RobotoMono-Regular"` | Code / Monospace | `13px`, `16px`, `20px` (e.g. `"RobotoMono-Regular-16"`) |
| `"ProggyClean"` | Bitmap Monospace | `13px` fixed (Classic ImGui embedded font) |
| `"ProggyForever"` | Scalable Vector Monospace | Scalable default font |
| `"default"` | Active Default Font | Points to the primary default font |

*If you request a base name without a size (e.g. `imgui.PushFont("Roboto-Regular")` or `imgui.PushFont("RobotoMono-Regular")`), FlyWithLua automatically uses the primary size (`ImguiFontSize1`, default 13px).*

#### 2.2.1 Markdown Typography Font Wiring (`imgui.MD`)
When using the Markdown rendering engine (`imgui.MD`), FlyWithLua automatically connects text styles to the appropriate bundled TrueType fonts:
- **Headings (`#`, `##`, `###`):** Rendered with `Roboto-Medium` (scaled by heading level).
- **Body Text:** Rendered with `Roboto-Regular`.
- **Italic Text (`*italic*`):** Rendered with `Roboto-Italic`.
- **Inline Code (`code`) & Fenced Code Blocks (` ``` `):** Rendered with `RobotoMono-Regular`. If `RobotoMono-Regular` is not present, it gracefully falls back to `ProggyForever`.

---

### 2.3 Dynamic Point-Size Rescaling at Runtime
You are not limited to pre-baked sizes. You can pass a point size as an optional second argument:

```lua
-- Dynamically scale Roboto-Regular to 26px:
imgui.PushFont("Roboto-Regular", 26)
imgui.TextUnformatted("26px Dynamic Heading")
imgui.PopFont()
```

---

### 2.4 Adding Your Own Fonts

You have two simple ways to add custom fonts:

#### Method A: Zero-Config Folder Drop-In (Simplest)
1. Copy any TrueType (`.ttf`) or OpenType (`.otf`) file into:
   ```
   Resources/plugins/FlyWithLua/Custom_Fonts/
   ```
2. FlyWithLua automatically discovers the file, builds it into the font atlas at the 3 standard sizes (`13`, `16`, `20`), and registers it under its filename stem.
3. For example, dropping `Ubuntu-Bold.ttf` into the folder makes all of these immediately available:
   - `"Ubuntu-Bold-13"`
   - `"Ubuntu-Bold-16"`
   - `"Ubuntu-Bold-20"`
   - `"Ubuntu-Bold"` (primary size)
   - Or dynamic scaling: `imgui.PushFont("Ubuntu-Bold", 32)`

#### Method B: Custom INI Aliases & Custom Sizes
You can define semantic font nicknames and custom pixel sizes in `Resources/plugins/FlyWithLua/fwl_prefs.ini`:

```ini
; -----------------------------------------------------------------------------
; Custom Named Font Definitions
; Format: Font.<AliasName> = <FontFileName.ttf>, <SizeInPixels>
; -----------------------------------------------------------------------------
Font.HUD        = DSEG7Classic-Regular.ttf, 28
Font.Title      = Roboto-Medium.ttf, 24
Font.TinyLabel  = Roboto-Light.ttf, 11
```

In your script, simply call:
```lua
imgui.PushFont("HUD")
imgui.TextUnformatted("124.850")
imgui.PopFont()

imgui.PushFont("Title")
imgui.TextUnformatted("Navigation Display")
imgui.PopFont()
```

---

### 2.5 Querying Available Fonts in Lua
Scripts can dynamically discover all registered font names at runtime using `imgui.get_font_list()`:

```lua
local fonts = imgui.get_font_list()
for index, font_name in ipairs(fonts) do
    imgui.PushFont(font_name)
    imgui.TextUnformatted(string.format("%s: The quick brown fox", font_name))
    imgui.PopFont()
end
```

---

### 2.6 Built-In FontAwesome 5 Solid Icons (996 Glyphs) *(v2.9.0+)*
Every font loaded by FlyWithLua -- `default`, `ProggyForever`, `ProggyClean`, all bundled Roboto weights/sizes, and every custom `.ttf`/`.otf` in `Custom_Fonts/` -- automatically merges the complete **FontAwesome 5 Solid** icon set (996 icons) via `ImgFontAtlas::MergeFontAwesome()` with `-2px` optical balance. You **never** need to `PushFont` / `PopFont` just to draw an icon: drop an icon right into any label alongside your active text font. Because Dear ImGui `1.92.8` rasterizes glyphs dynamically on demand, unused icons consume **zero GPU texture memory** until a script actually draws them, and every rendered icon scales crisply with window zoom.

All 996 icons are exposed directly in Lua via `imgui.FA` (also aliased as `imgui.ICON_FA`) and the case-insensitive lookup helper `imgui.fa(name)`:

```lua
if imgui.Button(imgui.FA.PLANE .. " Launch Flight") then ... end
imgui.TextUnformatted(imgui.FA.VOLUME_UP .. " Audio   " .. imgui.FA.COG .. " Settings")

-- Case-insensitive / hyphen-tolerant lookup helper (also accepts "fa-*" or "ICON_FA_*"):
imgui.Button(imgui.fa("plane-departure") .. " Takeoff")
imgui.MD.Text("**Status:** " .. imgui.FA.CHECK_CIRCLE .. " Ready")
```

#### Cockpit-Friendly Sampling & Browsing All 996 Names
| Category | Popular `imgui.FA.*` Constants |
| :--- | :--- |
| **Aviation & Weather** | `PLANE`, `PLANE_DEPARTURE`, `PLANE_ARRIVAL`, `COMPASS`, `MAP_MARKER_ALT`, `ROUTE`, `TACHOMETER_ALT`, `WIND`, `CLOUD` |
| **Controls & Setup** | `PLAY`, `PAUSE`, `STOP`, `SYNC`, `UNDO`, `SLIDERS_H`, `COG`, `WRENCH`, `POWER_OFF` |
| **Audio & Comms** | `VOLUME_UP`, `VOLUME_MUTE`, `HEADPHONES`, `MICROPHONE`, `BROADCAST_TOWER`, `BELL` |
| **Status & Visibility** | `CHECK_CIRCLE`, `EXCLAMATION_TRIANGLE`, `INFO_CIRCLE`, `TIMES_CIRCLE`, `LOCK`, `UNLOCK`, `EYE`, `EYE_SLASH` |
| **Files & Actions** | `FOLDER_OPEN`, `SAVE`, `COPY`, `TRASH`, `SEARCH`, `PLUS`, `MINUS`, `EXTERNAL_LINK_ALT` |

To explore all 996 available icons:
- **Online gallery:** Browse the **FontAwesome 5 Free Solid** catalog at [fontawesome.com/v5/search?m=free&s=solid](https://fontawesome.com/v5/search?m=free&s=solid) -- pass any icon's web name straight to `imgui.fa("plane-departure")` or uppercase with underscores as `imgui.FA.PLANE_DEPARTURE`.
- **In-sim autocomplete & Lua enumeration:** Type `imgui.FA.` in the Developer Console `lua>` prompt for live autocomplete, or iterate all 996 `(name, glyph)` entries in Lua with `for name, glyph in pairs(imgui.FA) do ... end`.

*(Raw UTF-8 FontAwesome codepoints also work anywhere text is rendered, including `imgui.Text`, `imgui.Button`, `imgui.MD.Text`, `imgui.StyledText`, and `bubble()`.)*

---

## 3. The Legacy Slot System (100% Backward Compatible)

FlyWithLua preserves complete compatibility with scripts written for William Good's original 9-slot integer font system.

### 3.1 Legacy Usage
```lua
imgui_push_font(1) -- Select font slot 1
imgui.TextUnformatted("Text in Slot 1")
imgui.PopFont()

imgui_push_font(5) -- Select font slot 5
imgui.TextUnformatted("Text in Slot 5")
imgui.PopFont()
```

### 3.2 Legacy Slot Mapping Table
By default, the 9 integer slots are pre-configured as follows:

| Slot Number | Font File | Default Size | Description |
| :---: | :--- | :---: | :--- |
| **1** | `Roboto-Light.ttf` | 13px | Font 1, Size 1 |
| **2** | `Roboto-Light.ttf` | 16px | Font 1, Size 2 |
| **3** | `Roboto-Light.ttf` | 20px | Font 1, Size 3 |
| **4** | `Roboto-Regular.ttf` | 13px | Font 2, Size 1 |
| **5** | `Roboto-Regular.ttf` | 16px | Font 2, Size 2 |
| **6** | `Roboto-Regular.ttf` | 20px | Font 2, Size 3 |
| **7** | `Roboto-Medium.ttf` | 13px | Font 3, Size 1 |
| **8** | `Roboto-Medium.ttf` | 16px | Font 3, Size 2 |
| **9** | `Roboto-Medium.ttf` | 20px | Font 3, Size 3 |

### 3.3 Legacy INI Configuration (`fwl_prefs.ini`)
To alter the sizes or files assigned to slots 1-9, configure these keys in `fwl_prefs.ini`:

```ini
; Font sizes for slots (1, 4, 7), (2, 5, 8), and (3, 6, 9)
ImguiFontSize1 = 13
ImguiFontSize2 = 16
ImguiFontSize3 = 20

; Set to 1 to replace Roboto with custom fonts for slots 1-9
UseCustomFonts = 0

ImguiCustomFont1 = Roboto-Light.ttf   ; Used for slots 1, 2, 3
ImguiCustomFont2 = Roboto-Regular.ttf ; Used for slots 4, 5, 6
ImguiCustomFont3 = Roboto-Medium.ttf  ; Used for slots 7, 8, 9
```

> [!TIP]
> Even if `UseCustomFonts = 1` is enabled to customize slots 1-9, FlyWithLua automatically keeps the standard bundled Roboto fonts loaded and accessible by name (`"Roboto-Regular-16"`, etc.) so that other community scripts never break!

---

## 4. Stack Safety & Crash Protection

In raw Dear ImGui, mismatched font calls can crash X-Plane. FlyWithLua incorporates rigorous safeguards:

### 4.1 Missing Font Fallback & Automatic Rescaling
If a script requests a font name or slot index that doesn't exist:
1. FlyWithLua extracts the requested size (e.g. from `"MissingFont-24"` or `imgui.PushFont("Ghost", 24)`).
2. It logs a friendly developer warning to `Log.txt`:
   ```
   FlyWithLua Warning: imgui.PushFont: Font 'MissingFont-24' not found, falling back to default font @ 24px.
   ```
3. It **pushes the default font rescaled to the requested point size**.
4. **Why this matters:** Because a font was pushed, the script's subsequent `imgui.PopFont()` call succeeds without a stack underflow assertion, and your UI layout preserves its intended proportions.

### 4.2 Empty Stack Guard (`PopFont`)
If a script mistakenly calls `imgui.PopFont()` more times than `PushFont()`:
- Raw ImGui triggers an unrecoverable assertion (`IM_ASSERT(g.FontStack.Size > 0)`).
- FlyWithLua verifies `ctx->FontStack.Size > 0` before popping. If empty, it logs a warning and returns cleanly, completely preventing simulator crashes.

---

## 5. Live Mid-Flight Font Reloading

You **do not need to restart X-Plane** or reload all simulator plugins when adding fonts or modifying configurations!

### Why a Reload is Needed (The Shared Font Atlas)
Dear ImGui renders text using a single, unified GPU texture known as the **Font Atlas**. In FlyWithLua, all floating windows share this single font atlas so that memory usage remains minimal and rendering stays ultra-fast. Because all available fonts and sizes are compiled into this shared atlas when FlyWithLua initializes, any time you drop a new font into `Custom_Fonts/` or change font sizes or aliases in `fwl_prefs.ini`, FlyWithLua needs to rebuild that shared atlas so your scripts can immediately use the new glyphs.

```mermaid
flowchart TD
    A["Drop .ttf/.otf into Custom_Fonts/ or edit fwl_prefs.ini"] --> B["Select Plugins > FlyWithLua > 'Reload all Lua script files'"]
    B --> C["FlyWithLua re-scans fonts & rebuilds the shared Font Atlas"]
    C --> D["Scripts restart & floating windows re-open with new fonts active!"]
```

### The 4-Step Font Workflow

1. **Add Your Font File:**  
   Copy any TrueType (`.ttf`) or OpenType (`.otf`) file into:
   ```
   Resources/plugins/FlyWithLua/Custom_Fonts/
   ```
2. **(Optional) Configure Aliases or Custom Sizes:**  
   If you want a custom pixel size or a shorthand alias name, open `Resources/plugins/FlyWithLua/fwl_prefs.ini` and add your entry (e.g. `Font.HUD = MyFont.ttf, 28`). If you skip this, FlyWithLua automatically registers the font at standard sizes (`13`, `16`, `20`) using its filename stem.
3. **Trigger the Live Reload:**  
   In X-Plane's top menu bar, simply select:  
   **Plugins > FlyWithLua > Reload all Lua script files**
4. **Immediate Mid-Flight Refresh:**  
   Within a single simulator frame, FlyWithLua closes any open floating windows, re-scans your font folders, rebuilds the shared font atlas, and re-executes your scripts. Your windows re-open with your new fonts immediately active!

> [!TIP]
> **Scripting Tip for Smooth Reloads:** Because reloading scripts closes and re-opens floating windows, having your script remember its open state or position ensures a seamless live-editing workflow while tweaking fonts mid-flight!

---

## 6. Complete Demo Scripts

Working font reference scripts are included in your FlyWithLua installation under `Resources/plugins/FlyWithLua/Scripts (disabled)/`:

- `imgui_named_fonts_demo.lua` -- named fonts, dynamic sizing, and live `imgui.get_font_list()` enumeration
- `LuiGee_Font_Demo.lua` -- LuiGee managed window showcasing typography, styles, and zoom scaling

Copy and paste into the **Developer Console** `lua>` prompt to run immediately:

```lua
run_script("Scripts (disabled)/imgui_named_fonts_demo.lua")
```

Or launch any script interactively from the Developer Console's **Run File** menu (press **`/`** or click the **`Path:`** bar inside the file picker to type or jump directly to any folder path), or copy the script into your `Scripts/` folder to load it automatically on startup!
