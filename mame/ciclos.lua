-- ciclos.lua - Juega la partida de prueba (como partida.lua) y apunta, al
-- final de cada frame, dónde está el 6809 (registros) y una suma de la RAM
-- de variables del juego. Sirve para encontrar el primer frame en que el port
-- se separa de MAME y así afinar los ciclos de cada instrucción.
--
-- Uso (desde la raíz del proyecto; tarda un par de minutos):
--   mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
--        -seconds_to_run 30 -autoboot_script mame/ciclos.lua
--
-- Escribe out/ciclos_mame.txt. Luego, en el port:
--   ./build/gng_headless --ciclos 1700 out/ciclos_port.txt tests/partida.txt
--   python3 tools/compare_ciclos.py out/ciclos_mame.txt out/ciclos_port.txt

local machine = manager.machine
local ioport = machine.ioport
local cpu = machine.devices[":maincpu"]
local space = cpu.spaces["program"]
local path = os.getenv("GNG_GUION") or "tests/partida.txt"
local HASTA = 1700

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

local out = io.open("out/ciclos_mame.txt", "w")
out:write("# frame pc a b x y u s dp cc suma_ram\n")
local function reg(n) return cpu.state[n].value end

local frame = 0
gng_keep = gng_keep or {}
gng_keep.ciclos = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    -- registros y suma de la RAM de variables (0000-07ff) al acabar el frame
    if frame <= HASTA then
        local sum = 0
        for a = 0x0000, 0x07ff do sum = (sum + space:read_u8(a) * (a % 251 + 1)) % 65521 end
        out:write(string.format("%d %04x %02x %02x %04x %04x %04x %04x %02x %02x %05d\n",
            frame, reg("PC"), reg("A"), reg("B"), reg("X"), reg("Y"), reg("U"), reg("S"),
            reg("DP"), reg("CC"), sum))
        if frame == HASTA then out:close(); print("[gng] out/ciclos_mame.txt listo") end
    end
    -- mismas pulsaciones que partida.lua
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
