-- ram_frames.lua - Juega la partida de prueba (como ciclos.lua) y guarda la RAM
-- de trabajo del 6809 (0000-1fff) en cada vblank entre dos frames, para ver
-- qué variables se separan entre MAME y el port.
--
-- Uso (desde la raíz del proyecto; frames por defecto 1290-1310):
--   mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
--        -seconds_to_run 25 -autoboot_script mame/ram_frames.lua
-- (otros frames: GNG_DESDE=... GNG_HASTA=... delante del comando)
--
-- Escribe out/ram_mame.bin. Luego, en el port:
--   ./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt
--   python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin

local machine = manager.machine
local ioport = machine.ioport
local space = machine.devices[":maincpu"].spaces["program"]
local path = os.getenv("GNG_GUION") or "tests/partida.txt"
local DESDE = tonumber(os.getenv("GNG_DESDE") or "1290")
local HASTA = tonumber(os.getenv("GNG_HASTA") or "1310")

local presses = {}
for line in io.lines(path) do
    local from, to, keys = line:match("^%s*(%d+)%s+(%d+)%s+(%S+)")
    if from then presses[#presses + 1] = { tonumber(from), tonumber(to), keys } end
end
local KEYS = {
    c = { ":SYSTEM", "Coin 1" }, s = { ":SYSTEM", "1 Player Start" },
    r = { ":P1", "P1 Right" }, l = { ":P1", "P1 Left" }, u = { ":P1", "P1 Up" },
    d = { ":P1", "P1 Down" }, f = { ":P1", "P1 Button 1" }, j = { ":P1", "P1 Button 2" },
}
local function field(k)
    local p = ioport.ports[KEYS[k][1]]
    return p and p.fields[KEYS[k][2]]
end

local out = io.open("out/ram_mame.bin", "wb")
local frame = 0
gng_keep = gng_keep or {}
gng_keep.ram = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    if frame >= DESDE and frame <= HASTA then
        local t = { string.pack("<I4", frame) }
        for a = 0x0000, 0x1fff do t[#t + 1] = string.char(space:read_u8(a)) end
        out:write(table.concat(t))
        if frame == HASTA then out:close(); print("[gng] out/ram_mame.bin listo") end
    end
    local down = {}
    for _, p in ipairs(presses) do
        if frame >= p[1] and frame <= p[2] then
            for k in p[3]:gmatch(".") do down[k] = true end
        end
    end
    for k, _ in pairs(KEYS) do
        local fl = field(k)
        if fl then fl:set_value(down[k] and 1 or 0) end
    end
end)
