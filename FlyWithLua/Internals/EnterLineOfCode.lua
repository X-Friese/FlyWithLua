-- EnterLineOfCode.lua
-- Replaces the legacy 2013 OpenGL red-bar input overlay with the native
-- FlyWithLua Developer Console (protected Lua prompt + DataRef inspector).
-- Preserves the classic "Enter a line of code" macro and
-- "FlyWithLua/debugging/enter_code" command for full backwards compatibility.

create_command(
    "FlyWithLua/debugging/enter_code",
    "enter some Lua code",
    'command_once("FlyWithLua/dev_console/open_prompt"); if _fwl_legacy_enter_code_notice then _fwl_legacy_enter_code_notice() end',
    "",
    ""
)

add_macro(
    "Enter a line of code",
    'command_once("FlyWithLua/dev_console/open_prompt"); if _fwl_legacy_enter_code_notice then _fwl_legacy_enter_code_notice() end'
)
