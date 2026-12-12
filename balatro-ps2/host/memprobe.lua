-- memprobe.lua - PC harness only: logs Lua heap and live pictures every 300 frames.
local real_stop, frames, peak, peak_img = stopDrawing, 0, 0, 0
stopDrawing = function()
    frames = frames + 1
    local kb = collectgarbage("count")
    local n = __imgcount()
    if kb > peak then peak = kb end
    if n > peak_img then peak_img = n end
    if frames % 300 == 0 then
        __log(string.format("MEM frame %d: lua heap %.0f KB (peak %.0f), pictures %d (peak %d)\n", frames, kb, peak, n, peak_img))
    end
    return real_stop()
end
