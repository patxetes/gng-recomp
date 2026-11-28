-- dump_frame.lua - Captura el estado de vídeo de Ghosts'n Goblins desde MAME.
--
-- Uso (desde la raíz del proyecto):
--   mame gngb -rompath roms -snapshot_directory snap -plugins -noplugin data \
--        -autoboot_script mame/dump_frame.lua
--
-- Juega normalmente y pulsa INICIO (tecla Home) cuando quieras capturar.
-- Cada pulsación guarda:
--   out/frame_NNN.bin   paleta + RAM + scroll (lo lee tools/render_frame.py)
--   una captura de MAME en snap/gngb/ (para comparar con nuestro render)
--
-- Formato de frame_NNN.bin (versión 2):
--   "GNGF" (4) | versión (1) | paleta cruda 3900-39ff + 3800-38ff (512) | scroll bg (4) | RAM 0000-2fff (12288)

local KEY    = "KEYCODE_HOME"   -- cámbiala aquí si te molesta
local OUTDIR = "out"

local machine = manager.machine
local space   = machine.devices[":maincpu"].spaces["program"]
local input   = machine.input
local key     = input:code_from_token(KEY)

-- IMPORTANTE: MAME desactiva taps y notificadores cuando Lua libera el objeto
-- que los representa. Por eso los guardamos en una tabla GLOBAL (gng_keep).
gng_keep = {}

-- Los registros de scroll (0x3b08-0x3b0b) son de solo escritura: no se pueden
-- leer, así que "escuchamos" lo que la CPU escribe en ellos.
local scroll = { 0, 0, 0, 0 }
gng_keep.scroll_tap = space:install_write_tap(0x3b08, 0x3b0b, "gng_scroll",
    function(offset, data, mask)
        scroll[(offset & 3) + 1] = data & 0xff
    end)

-- Paleta: guardamos los 512 bytes EN CRUDO: primero 0x3900-0x39ff (BBBBxxxx,
-- el "share" que MAME llama palette) y luego 0x3800-0x38ff (RRRRGGGG, palette_ext).
-- La conversión a RGB la hace Python, así un error de formato se corrige allí
-- sin tener que volver a capturar.
local function palette_raw()
    local out = {}
    local ok = pcall(function()
        local p = machine.memory.shares[":palette"]
        local e = machine.memory.shares[":palette_ext"]
        for i = 0, 255 do out[#out + 1] = string.char(p:read_u8(i)) end
        for i = 0, 255 do out[#out + 1] = string.char(e:read_u8(i)) end
    end)
    if ok and #out == 512 then return table.concat(out), "shares" end
    out = {}
    for a = 0x3900, 0x39ff do out[#out + 1] = string.char(space:read_u8(a)) end
    for a = 0x3800, 0x38ff do out[#out + 1] = string.char(space:read_u8(a)) end
    return table.concat(out), "bus"
end

-- La placa no dibuja los sprites desde la RAM directamente: en cada vblank copia
-- 0x1e00-0x1fff a un búfer y pinta desde ahí. Lo que se ve en pantalla son, por
-- tanto, los sprites del frame ANTERIOR. Guardamos una copia en cada frame y al
-- capturar usamos la anterior, para que coincida con lo que muestra MAME.
local prev_sprites = nil

local function read_sprites()
    local out = {}
    for a = 0x1e00, 0x1fff do out[#out + 1] = string.char(space:read_u8(a)) end
    return table.concat(out)
end

local function ram_dump()
    local out = {}
    for a = 0x0000, 0x2fff do out[#out + 1] = string.char(space:read_u8(a)) end
    local ram = table.concat(out)
    if prev_sprites then
        ram = ram:sub(1, 0x1e00) .. prev_sprites .. ram:sub(0x2001)
    end
    return ram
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
    local pal, how = palette_raw()
    local f, err = io.open(name, "wb")
    if not f then
        print("[gng] No puedo escribir " .. name .. ": " .. tostring(err) ..
              "  (¿existe la carpeta out/ y lanzaste MAME desde la raíz?)")
        return
    end
    f:write("GNGF", string.char(2), pal,
            string.char(scroll[1], scroll[2], scroll[3], scroll[4]), ram_dump())
    f:close()
    machine.video:snapshot()
    print(string.format("[gng] Guardado %s (paleta vía %s, scroll x=%d y=%d)", name, how,
          scroll[1] | (scroll[2] << 8), scroll[3] | (scroll[4] << 8)))
end

local was_pressed = false
local frames = 0
gng_keep.frame_sub = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == 120 then print("[gng] Notificador de frames activo: ya puedes capturar.") end
    local pressed = input:code_pressed(key)
    if pressed and not was_pressed then dump() end
    was_pressed = pressed
    prev_sprites = read_sprites()
end)

print("[gng] dump_frame.lua cargado. Pulsa INICIO (Home) para capturar.")
