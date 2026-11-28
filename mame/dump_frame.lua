-- dump_frame.lua - Captura el estado de vídeo de Ghosts'n Goblins desde MAME.
--
-- Uso (desde la raíz del proyecto):
--   mame gnga -rompath roms -autoboot_script mame/dump_frame.lua
--
-- Juega normalmente y pulsa INICIO (tecla Home) cuando quieras capturar.
-- Cada pulsación guarda:
--   out/frame_NNN.bin   paleta + RAM + scroll (lo lee tools/render_frame.py)
--   una captura de MAME en snap/gnga/ (para comparar con nuestro render)
--
-- Formato de frame_NNN.bin (versión 1):
--   "GNGF" (4) | versión (1) | paleta RGB 256x3 (768) | scroll bg (4) | RAM 0000-2fff (12288)

local KEY    = "KEYCODE_HOME"   -- cámbiala aquí si te molesta
local OUTDIR = "out"

local machine = manager.machine
local space   = machine.devices[":maincpu"].spaces["program"]
local input   = machine.input
local key     = input:code_from_token(KEY)

-- Los registros de scroll (0x3b08-0x3b0b) son de solo escritura: no se pueden
-- leer, así que "escuchamos" lo que la CPU escribe en ellos.
local scroll = { 0, 0, 0, 0 }
local scroll_tap = space:install_write_tap(0x3b08, 0x3b0b, "gng_scroll",
    function(offset, data, mask)
        scroll[(offset & 3) + 1] = data & 0xff
    end)

-- Paleta: intentamos pedírsela ya decodificada al dispositivo de paleta de MAME;
-- si esta versión de MAME no lo permite, la leemos en crudo y la decodificamos.
local function palette_rgb()
    local out = {}
    local ok = pcall(function()
        local pal = machine.devices[":palette"].palette
        for i = 0, 255 do
            local c = pal:entry_color(i)
            out[#out + 1] = string.char((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff)
        end
    end)
    if ok and #out == 256 then return table.concat(out), "dispositivo" end

    out = {}
    local p = machine.memory.shares[":palette"]
    local e = machine.memory.shares[":palette_ext"]
    for i = 0, 255 do
        local a, b = p:read_u8(i), e:read_u8(i)        -- RRRRGGGG / BBBBxxxx
        out[#out + 1] = string.char((a >> 4) * 17, (a & 15) * 17, (b >> 4) * 17)
    end
    return table.concat(out), "RAM"
end

local function ram_dump()
    local out = {}
    for a = 0x0000, 0x2fff do out[#out + 1] = string.char(space:read_u8(a)) end
    return table.concat(out)
end

local function next_name()
    for n = 0, 999 do
        local name = string.format("%s/frame_%03d.bin", OUTDIR, n)
        local f = io.open(name, "rb")
        if not f then return name end
        f:close()
    end
end

local function dump()
    local name = next_name()
    local pal, how = palette_rgb()
    local f, err = io.open(name, "wb")
    if not f then
        print("[gng] No puedo escribir " .. name .. ": " .. tostring(err) ..
              "  (¿existe la carpeta out/ y lanzaste MAME desde la raíz?)")
        return
    end
    f:write("GNGF", string.char(1), pal,
            string.char(scroll[1], scroll[2], scroll[3], scroll[4]), ram_dump())
    f:close()
    machine.video:snapshot()
    print(string.format("[gng] Guardado %s (paleta vía %s, scroll x=%d y=%d)", name, how,
          scroll[1] | (scroll[2] << 8), scroll[3] | (scroll[4] << 8)))
end

local was_pressed = false
local frame_sub = emu.add_machine_frame_notifier(function()
    local pressed = input:code_pressed(key)
    if pressed and not was_pressed then dump() end
    was_pressed = pressed
end)

print("[gng] dump_frame.lua cargado. Pulsa INICIO (Home) para capturar.")
