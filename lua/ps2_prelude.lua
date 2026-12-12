-- =====================================================================
-- ps2_prelude.lua - runs before the DS game's index.lua.
--
-- Defines the parts of the MicroLua / uLibrary API that are plain Lua
-- (constants, Color, Timer, Keys/Controls, System) on top of the few C
-- functions bind.c provides (__pad, __ms, __layout, ...), and makes
-- dofile() / io.open() read from BALATRO.PAK / the save folder.
-- The game's own scripts are NOT modified.
-- =====================================================================

SCREEN_UP, SCREEN_DOWN, SCREEN_BOTH = 1, 0, 2
RAM, VRAM = 0, 1

-- ---- Color: 15-bit like the DS (r,g,b = 0..31 | 0x8000) ----------------
Color = {}
function Color.new(r, g, b)
    return math.floor(r) + math.floor(g) * 32 + math.floor(b) * 1024 + 32768
end
function Color.new256(r, g, b)
    return Color.new(math.floor(r / 8), math.floor(g / 8), math.floor(b / 8))
end

-- ---- Timer (milliseconds) ---------------------------------------------
Timer = {}
local TimerMT = {}
TimerMT.__index = TimerMT
function Timer.new() return setmetatable({ acc = 0, base = 0, running = false }, TimerMT) end
function TimerMT:start() if not self.running then self.running = true; self.base = __ms() end end
function TimerMT:stop()
    if self.running then self.acc = self.acc + (__ms() - self.base); self.running = false end
end
function TimerMT:reset(v) self.acc = v or 0; self.base = __ms() end
function TimerMT:getTime() return self.acc + (self.running and (__ms() - self.base) or 0) end

-- ---- Pad: DualShock 2 -> DS key names ----------------------------------
-- Cross = A, Circle = B, Triangle = X, Square = Y, L1 = L, R1 = R.
-- D-pad and left stick = arrows. START / SELECT as printed.
-- L2 + R2 together switch the screen layout (stacked / 1:1 / side by side).
local NAMES = { "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select", "L2", "R2" }
Keys = { newPress = {}, held = {}, released = {} }
Stylus = { newPress = false, held = false, released = false, X = 0, Y = 0, deltaX = 0, deltaY = 0 }
local prev, layout = {}, 0
Controls = {}
function Controls.read()
    local m = __pad()
    for i, n in ipairs(NAMES) do
        local now = (math.floor(m / 2 ^ (i - 1)) % 2) == 1
        local was = prev[n] or false
        Keys.held[n] = now
        Keys.newPress[n] = now and not was
        Keys.released[n] = was and not now
        prev[n] = now
    end
    if Keys.held.L2 and Keys.held.R2 and (Keys.newPress.L2 or Keys.newPress.R2) then
        layout = (layout + 1) % 3
        __layout(layout)
    end
end

-- ---- System: the PS2 manages VRAM itself, so report "plenty" ------------
System = {
    CurrentVramFree = function() return 1024 * 1024 end,
    CurrentPalFree = function() return 65536 end,
}

-- ---- scripts come from the pak; saves go next to it --------------------
local orig_loadstring = loadstring
local PS2_APPLIED = false
local function ps2_apply_tweaks()
    -- The DS can only keep ~22 pictures alive; the PS2 uploads to VRAM on demand.
    if SPRITE_CACHE_MAX then SPRITE_CACHE_MAX = 40 end
end

function dofile(path)
    local src = __readscript(path)
    if not src then error("cannot open " .. tostring(path), 2) end
    local fn, err = orig_loadstring(src, "@" .. path)
    if not fn then error(err, 0) end
    local r = fn()
    if path == "src/menus.lua" and not PS2_APPLIED then
        PS2_APPLIED = true
        ps2_apply_tweaks()
    end
    return r
end

local base = __savepath()
local real_open = io.open
io.open = function(p, mode) return real_open(base .. p, mode) end

function __traceback(msg) return debug.traceback(tostring(msg), 2) end
