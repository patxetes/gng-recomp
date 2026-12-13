-- prueba_larga.lua - Juega en MAME una partida grabada con el port y guarda la
-- RAM de trabajo del 6809 (0000-1fff) en cada frame, para compararla entera.
--
-- 1. Graba en el port una partida desde que se enciende la placa, en 4:3 (o con
--    los márgenes del 16:9 como la placa), sin trucos y sin procesador rápido:
--      gng --grabar
-- 2. Saca las entradas y la RAM del port (desde la raíz del proyecto):
--      ./build/gng_headless --prueba-larga ~/.config/gng-recomp/grabaciones/FICHERO.gnginp
-- 3. Juega la misma partida en MAME (el set que diga el paso 2, normalmente gngb):
--      mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
--           -video none -autoboot_script mame/prueba_larga.lua
-- 4. Compara:
--      python3 tools/compare_ram_frames.py --resumen out/ram_mame_largo.bin out/ram_port_largo.bin
--
-- Lee out/entradas_largas.txt («FRAME SISTEMA P1 P2» en hexadecimal, activo a 0,
-- en cada cambio; los DIP en la cabecera) y escribe out/ram_mame_largo.bin
-- (4 bytes con el número de frame + 8 KB de RAM, como ram_frames.lua).
-- MAME se cierra solo al llegar al final de la partida.

local machine = manager.machine
local ioport = machine.ioport
local space = machine.devices[":maincpu"].spaces["program"]
local path = os.getenv("GNG_ENTRADAS") or "out/entradas_largas.txt"

-- Entradas: lista ordenada de { frame, sistema, p1, p2 }
local entries, dsw, last_frame = {}, nil, nil
for line in io.lines(path) do
    local a, b = line:match("^# dsw (%x+) (%x+)")
    if a then dsw = { tonumber(a, 16), tonumber(b, 16) } end
    local f, s, p1, p2 = line:match("^(%d+) (%x+) (%x+) (%x+)")
    if f then
        entries[#entries + 1] = { tonumber(f), tonumber(s, 16), tonumber(p1, 16), tonumber(p2, 16) }
    end
    local fin = line:match("^(%d+) fin")
    if fin then last_frame = tonumber(fin) end
end
if #entries == 0 or not last_frame then
    print("[gng] " .. path .. " no tiene entradas: ejecuta antes gng_headless --prueba-larga")
    machine:exit()
    return
end
print(string.format("[gng] %d cambios de entradas, %d frames", #entries, last_frame))

-- Los DIP de la grabación (se leen al arrancar, así que van antes del primer frame)
if dsw then
    for i, tag in ipairs({ ":DSW1", ":DSW2" }) do
        local p = ioport.ports[tag]
        if p then
            for _, fld in pairs(p.fields) do
                pcall(function() fld.user_value = dsw[i] & fld.mask end)
            end
            local got = p:read() & 0xff
            if got ~= dsw[i] then
                print(string.format("[gng] AVISO: %s = %02x en MAME y %02x en la grabación; cámbialo en el menú de MAME (Tab > DIP Switches)", tag, got, dsw[i]))
            end
        end
    end
end

-- Cada bit de cada puerto a su control de MAME (por máscara, sin depender del nombre)
local ports = {}
for i, tag in ipairs({ ":SYSTEM", ":P1", ":P2" }) do
    local p = ioport.ports[tag]
    local list = {}
    if p then
        for _, fld in pairs(p.fields) do
            if fld.type_class ~= "dipswitch" and fld.type_class ~= "config" then list[#list + 1] = fld end
        end
    else
        print("[gng] AVISO: no encuentro el puerto " .. tag)
    end
    ports[i] = list
end
local function set_inputs(e)
    for i = 1, 3 do
        local pressed = ~e[i + 1] & 0xff        -- activo a 0
        for _, fld in ipairs(ports[i]) do
            local v = (pressed & fld.mask) ~= 0 and 1 or 0
            pcall(function() fld:set_value(v) end)
        end
    end
end

local function read_ram()
    local ok, s = pcall(function() return space:read_range(0x0000, 0x1fff, 8) end)
    if ok and s and #s == 0x2000 then return s end
    local t = {}
    for a = 0x0000, 0x1fff do t[#t + 1] = string.char(space:read_u8(a)) end
    return table.concat(t)
end

local out = io.open("out/ram_mame_largo.bin", "wb")
local frame, idx = 0, 1
set_inputs(entries[1])
gng_keep = gng_keep or {}
gng_keep.larga = emu.add_machine_frame_notifier(function()
    if not out then return end
    frame = frame + 1
    out:write(string.pack("<I4", frame) .. read_ram())
    if frame >= last_frame then
        out:close()
        out = nil
        print("[gng] out/ram_mame_largo.bin listo")
        machine:exit()
        return
    end
    -- las entradas del frame que viene (la misma numeración que el guion de ram_frames.lua)
    while idx < #entries and entries[idx + 1][1] <= frame do idx = idx + 1 end
    set_inputs(entries[idx])
    if frame % 3600 == 0 then print(string.format("[gng] %d / %d frames", frame, last_frame)) end
end)
