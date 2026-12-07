-- Resolve the module root from this file, not the process working directory.
local source = debug.getinfo(1, "S").source
local script_path = source:sub(1, 1) == "@" and source:sub(2) or "lua/main.lua"
script_path = script_path:gsub("\\", "/")
local script_dir = script_path:match("^(.*)/") or "."

package.path = script_dir .. "/?.lua;"
    .. script_dir .. "/?/init.lua;"
    .. package.path

-- Lua's default file searcher may use ANSI file APIs on Windows. Load
-- project modules through the native UTF-8 filesystem bridge instead.
local ui = require("ui")
table.insert(package.searchers, 2, function(module_name)
    local relative = module_name:gsub("%.", "/")
    for template in package.path:gmatch("[^;]+") do
        local path = template:gsub("%?", relative)
        local content = ui.read_file(path)
        if content then
            local loader, load_error = load(content, "@" .. path, "t")
            if loader then return loader end
            return "\n\t" .. tostring(load_error)
        end
    end
    return "\n\tno Lua module found in UTF-8 paths: " .. module_name
end)

require("void.app").run()
