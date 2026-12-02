-- sonidos.lua - Inyecta comandos de sonido en MAME en frames concretos, para
-- comparar la placa de sonido de MAME con la nuestra en igualdad de condiciones.
--
--   GNG_SONIDOS=tests/sonidos_1.txt mame gngb -rompath roms -plugins -noplugin data \
--        -nothrottle -wavwrite out/mame_sonidos_1.wav -seconds_to_run 18 \
--        -autoboot_script mame/sonidos.lua
--
-- El fichero tiene líneas "FRAME COMANDO" (comando en hexadecimal). Se escriben
-- en 3a00 a través del bus del 6809, igual que lo haría el propio juego.

local path = os.getenv("GNG_SONIDOS") or "tests/sonidos_1.txt"
local space = manager.machine.devices[":maincpu"].spaces["program"]
local events = {}
for line in io.lines(path) do
    local fr, v = line:match("^%s*(%d+)%s+(%x+)")
    if fr then events[tonumber(fr)] = tonumber(v, 16) end
end
print("[gng] comandos de sonido de " .. path)

local frame = 0
gng_keep = gng_keep or {}
gng_keep.sonidos = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    local v = events[frame]
    if v then space:write_u8(0x3a00, v) end
end)
