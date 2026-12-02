-- partida.lua - Hace que MAME juegue la misma partida simulada que nuestro
-- gng_headless (mismo guion, mismas pulsaciones en los mismos frames), para
-- comparar el audio o el vídeo de los dos.
--
-- Uso (desde la raíz del proyecto):
--   mame gngb -rompath roms -plugins -noplugin data -nothrottle \
--        -wavwrite out/mame_partida.wav -seconds_to_run 38 \
--        -autoboot_script mame/partida.lua
--
-- Guion: tests/partida.txt (o el fichero de la variable de entorno GNG_GUION).
-- Además guarda en out/dips.txt los valores de los DIP switches de MAME.

local machine = manager.machine
local ioport = machine.ioport
local path = os.getenv("GNG_GUION") or "tests/partida.txt"

local presses = {}
for line in io.lines(path) do
    local from, to, keys = line:match("^%s*(%d+)%s+(%d+)%s+(%S+)")
    if from then presses[#presses + 1] = { tonumber(from), tonumber(to), keys } end
end
print(string.format("[gng] guion %s: %d pulsaciones", path, #presses))

-- Nombre del puerto y del campo de MAME para cada tecla del guion
local KEYS = {
    c = { ":SYSTEM", "Coin 1" },
    s = { ":SYSTEM", "1 Player Start" },
    r = { ":P1", "P1 Right" },
    l = { ":P1", "P1 Left" },
    u = { ":P1", "P1 Up" },
    d = { ":P1", "P1 Down" },
    f = { ":P1", "P1 Button 1" },
    j = { ":P1", "P1 Button 2" },
}

local function field(k)
    local p = ioport.ports[KEYS[k][1]]
    return p and p.fields[KEYS[k][2]]
end

-- Comprobar nombres al empezar (si alguno falla, lo decimos)
for k, _ in pairs(KEYS) do
    if not field(k) then
        print("[gng] AVISO: no encuentro el control '" .. KEYS[k][2] .. "' en " .. KEYS[k][1])
    end
end

-- DIP switches tal como los tiene MAME
local f = io.open("out/dips.txt", "w")
for _, tag in ipairs({ ":DSW1", ":DSW2" }) do
    local p = ioport.ports[tag]
    if p then
        local line = string.format("%s = 0x%02x", tag, p:read() & 0xff)
        print("[gng] " .. line)
        if f then f:write(line .. "\n") end
        for name, fld in pairs(p.fields) do
            if f then f:write(string.format("   %-28s mask 0x%02x  valor 0x%02x\n", name, fld.mask, fld.defvalue)) end
        end
    end
end
if f then f:close() end

local frame = 0
gng_keep = gng_keep or {}
gng_keep.partida = emu.add_machine_frame_notifier(function()
    frame = frame + 1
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
