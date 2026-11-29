-- EnterLineOfCode.lua
-- Replaces the legacy 2013 OpenGL red-bar input overlay with the native
-- FlyWithLua Developer Console (protected Lua prompt + DataRef inspector).
-- Preserves the classic "Enter a line of code" macro and
-- "FlyWithLua/debugging/enter_code" command for full backwards compatibility.

create_command(
    "FlyWithLua/debugging/enter_code",
    "Open FlyWithLua Developer Console (protected Lua prompt)",
    'command_once("FlyWithLua/dev_console/open_prompt")',
    "",
    ""
)

add_macro("Enter a line of code", 'command_once("FlyWithLua/dev_console/open_prompt")')
