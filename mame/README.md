# MAME scripts

**[Leer en castellano](#scripts-para-mame)**

Lua scripts used to verify the port against MAME (`gngb` set, MAME 0.289). Each
script explains its usage in its first lines; the whole procedure is in
[docs/DEVELOPMENT.md](../docs/DEVELOPMENT.md#verification-against-mame).

| Script | What it does |
|---|---|
| `ram_frames.lua` | Plays the test game and dumps the 6809 RAM every frame (`out/ram_mame.bin`) |
| `partida.lua` | Plays the test game (`tests/partida.txt`), for audio recordings |
| `sonidos.lua` | Injects sound commands during the start-up RAM test |
| `ciclos.lua` | CPU registers and RAM checksum per frame |
| `dump_frame.lua` | Captures video memory to render frames with `tools/render_frame.py` |
| `trace.cmd` | Debugger commands used by `tools/trace_mame.sh` |

## Scripts para MAME

Scripts Lua para verificar el port contra MAME (set `gngb`, MAME 0.289). Cada
uno explica su uso en sus primeras líneas; el procedimiento completo está en
[docs/DEVELOPMENT.es.md](../docs/DEVELOPMENT.es.md#verificación-contra-mame).
