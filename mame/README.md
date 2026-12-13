<div align="center">

# 🧪 MAME scripts · Scripts para MAME

**Lua scripts that check the port against MAME · Scripts Lua que comprueban el port contra MAME**

<sub>[🏠 README](../README.md) · [🛠️ Development](../docs/DEVELOPMENT.md#verification-against-mame) · [🛠️ Desarrollo](../docs/DEVELOPMENT.es.md#verificacion-contra-mame) · [🇪🇸 Castellano](#castellano)</sub>

</div>

<a id="english"></a>
## 🇬🇧 English

Lua scripts used to verify the port against MAME (`gngb` set, MAME 0.289). Each script explains its
usage in its first lines; the whole procedure is in
[docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md#verification-against-mame).

| Script | What it does |
|---|---|
| `ram_frames.lua` | Plays the test game and dumps the 6809 RAM every frame (`out/ram_mame.bin`) |
| `prueba_larga.lua` | Plays a whole game recorded with the port (`gng --grabar`) and dumps the RAM every frame (`out/ram_mame_largo.bin`) |
| `partida.lua` | Plays the test game (`tests/partida.txt`), for audio recordings |
| `sonidos.lua` | Injects sound commands during the start-up RAM test |
| `ciclos.lua` | CPU registers and RAM checksum per frame |
| `dump_frame.lua` | Captures video memory to render frames with `tools/render_frame.py` |
| `trace.cmd` | Debugger commands used by `tools/trace_mame.sh` |

<a id="castellano"></a>
## 🇪🇸 Castellano

Scripts Lua para verificar el port contra MAME (set `gngb`, MAME 0.289). Cada uno explica su uso en
sus primeras líneas; el procedimiento completo está en
[docs/DEVELOPMENT.es.md](../docs/DEVELOPMENT.es.md#verificacion-contra-mame).

| Script | Qué hace |
|---|---|
| `ram_frames.lua` | Juega la partida de prueba y vuelca la RAM del 6809 en cada frame (`out/ram_mame.bin`) |
| `prueba_larga.lua` | Juega una partida entera grabada con el port (`gng --grabar`) y vuelca la RAM en cada frame (`out/ram_mame_largo.bin`) |
| `partida.lua` | Juega la partida de prueba (`tests/partida.txt`), para grabar el audio |
| `sonidos.lua` | Inyecta comandos de sonido durante el test de RAM del arranque |
| `ciclos.lua` | Registros de la CPU y suma de control de la RAM en cada frame |
| `dump_frame.lua` | Captura la memoria de vídeo para dibujar frames con `tools/render_frame.py` |
| `trace.cmd` | Órdenes del depurador que usa `tools/trace_mame.sh` |
