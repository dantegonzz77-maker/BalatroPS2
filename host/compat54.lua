-- compat54.lua - PC TEST HARNESS ONLY.
-- The game was written for Lua 5.1 (MicroLua on the DS); the PS2 build embeds
-- real Lua 5.1.5, so this file is NOT used there. It lets the harness, which
-- only has Lua 5.4 available, run the same scripts.
unpack = unpack or table.unpack
loadstring = loadstring or load
math.pow = math.pow or function(a, b) return a ^ b end
math.log10 = math.log10 or function(x) return math.log(x, 10) end
table.getn = table.getn or function(t) return #t end

-- 5.1 truncated floats passed to %d; 5.4 raises an error
local sfmt = string.format
string.format = function(fmt, ...)
    local args = { ... }
    local n = select("#", ...)
    local i = 0
    for spec in fmt:gmatch("%%[%-%+ #0]*%d*%.?%d*([%a%%])") do
        if spec ~= "%" then
            i = i + 1
            local a = args[i]
            if type(a) == "number" and (spec == "d" or spec == "i" or spec == "x" or spec == "X"
                    or spec == "o" or spec == "c" or spec == "u") then
                args[i] = a >= 0 and math.floor(a) or math.ceil(a)
            end
        end
    end
    return sfmt(fmt, table.unpack(args, 1, n))
end

-- math.random with float arguments (5.1 floored them, 5.4 raises)
local mrandom = math.random
math.random = function(a, b)
    if a == nil then return mrandom() end
    a = math.floor(a)
    if b == nil then return mrandom(a) end
    return mrandom(a, math.floor(b))
end
