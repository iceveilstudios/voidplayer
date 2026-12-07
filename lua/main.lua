-- Resolve modules relative to this script so the app can be launched
-- from the repository root or by passing a custom script path.
local source = debug.getinfo(1, "S").source
local script_path = source:sub(1, 1) == "@" and source:sub(2) or "lua/main.lua"
script_path = script_path:gsub("\\", "/")
local script_dir = script_path:match("^(.*)/") or "."

package.path = script_dir .. "/?.lua;"
    .. script_dir .. "/?/init.lua;"
    .. package.path

require("void.app").run()
