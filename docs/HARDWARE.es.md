<div align="center">

# 🔌 Notas del hardware

**La placa de *Ghosts'n Goblins* por dentro: memoria, gráficos, sonido y variables del juego**

<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · **🔌 Hardware** · [Read in English](HARDWARE.md)</sub>

</div>

> [!NOTE]
> **Para jugar no hace falta nada de esto.** Son notas de referencia reunidas al hacer el port.
> Fuente principal: el driver de MAME,
> [`src/mame/capcom/gng.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/capcom/gng.cpp);
> el resto sale del desensamblado del juego y del propio port. Las direcciones son las de `gngb`
> salvo que se diga otra cosa.

- [🧱 La placa](#la-placa)
- [🎨 Gráficos](#graficos)
- [🗺️ Mapa de memoria de la CPU principal](#mapa-de-memoria-de-la-cpu-principal)
- [🎵 Mapa de memoria de la CPU de sonido](#mapa-de-memoria-de-la-cpu-de-sonido)
- [🧠 El programa principal](#el-programa-principal)
- [🔊 La placa de sonido](#la-placa-de-sonido)
- [📌 Variables de RAM](#variables-de-ram)
- [🎚️ DIP switches](#dip-switches)
- [🏰 Mapa de los niveles](#mapa-de-los-niveles)
- [🏆 La tabla de récords del juego](#la-tabla-de-records-del-juego)

<a id="la-placa"></a>
## 🧱 La placa

| Componente | Detalle |
|---|---|
| CPU principal | Motorola 6809 a 1,5 MHz |
| CPU de sonido | Zilog Z80 a 3 MHz |
| Sonido | 2 × Yamaha YM2203 (FM + SSG) |
| Pantalla | 256×224 visibles, horizontal, ~60 Hz |

```mermaid
flowchart LR
    ROM["ROM gg3-gg5<br/>(programa)"] --> CPU["6809<br/>1,5 MHz"]
    IN["Entradas y DIP<br/>3000-3004"] --> CPU
    CPU -->|RAM de vídeo, sprites, paleta, scroll| VID["Vídeo<br/>letras + fondo + sprites"]
    CPU -->|comando en 3A00| Z80["Z80<br/>3 MHz"]
    Z80 --> YM1["YM2203 n.º 1"]
    Z80 --> YM2["YM2203 n.º 2"]
    YM1 --> SP["Altavoz (mono)"]
    YM2 --> SP
```

<a id="graficos"></a>
## 🎨 Gráficos

| Capa | ROMs | Tamaño | Bits/píxel | Cantidad | Transparente |
|---|---|---|---|---|---|
| Letras | gg1 | 8×8 | 2 | 1024 | color 3 |
| Fondo | gg6–gg11 | 16×16 | 3 | 1024 | (opaco*) |
| Sprites | gg12–gg17 | 16×16 | 4 | 1024 (768 usados) | color 15 |

\* Tiles del fondo con el bit 3 del atributo: sus colores 0 y 6 se dibujan detrás de los sprites y
el resto delante.

- **La paleta no está en ROM:** la CPU la escribe en RAM. 256 colores de 12 bits: byte en 0x3800+i =
  RRRRGGGG, byte en 0x3900+i = BBBBxxxx (MAME llama «palette» a la mitad de 0x3900 y «palette_ext»
  a la de 0x3800).
- **Los sprites van con un frame de retraso:** en cada vblank la placa copia 0x1E00-0x1FFF a un
  búfer y dibuja desde él.
- `tools/render_frame.py` coincide con MAME en todos los píxeles salvo los sprites en movimiento
  (por ese frame de retraso).

<a id="mapa-de-memoria-de-la-cpu-principal"></a>
## 🗺️ Mapa de memoria de la CPU principal

Tal como está implementado en `src/runtime.c`:

| Dirección | Uso |
|---|---|
| 0000-1DFF | RAM de trabajo |
| 1E00-1FFF | RAM de sprites |
| 2000-27FF | RAM de vídeo de la capa de letras |
| 2800-2FFF | RAM de vídeo del fondo |
| 3000-3004 | Entradas: sistema, jugador 1, jugador 2, DIP 1, DIP 2 |
| 3800-39FF | Paleta |
| 3A00 | Comando para la CPU de sonido |
| 3B08-3B0B | Scroll X/Y del fondo |
| 3C00 | Watchdog |
| 3D00-3D07 | Imagen girada, contadores de monedas |
| 3E00 | Selector de banco (valores 0 a 4) |
| 4000-5FFF | Ventana de banco (8 KB): páginas 0-3 de gg5, o gg4 |
| 6000-7FFF | ROM fija (segunda mitad de gg4) |
| 8000-FFFF | ROM fija (gg3), con los vectores de interrupción al final |

<a id="mapa-de-memoria-de-la-cpu-de-sonido"></a>
## 🎵 Mapa de memoria de la CPU de sonido

| Dirección | Uso |
|---|---|
| 0000-7FFF | ROM (gg2) |
| C000-C7FF | RAM |
| C800 | Comando recibido del 6809 |
| E000-E001 | YM2203 n.º 1 |
| E002-E003 | YM2203 n.º 2 |

<a id="el-programa-principal"></a>
## 🧠 El programa principal

| Punto | Qué hace |
|---|---|
| **RESET → 6000** | Inicializa sprites, RAM de vídeo y scroll, pone el banco 3 y salta a 54FF |
| **IRQ → 65C4** | Una vez por frame: watchdog, contador de frames en `$20`, cambio de banco y despacho por una tabla de saltos según el estado del juego (`$02`) |
| **FIRQ, NMI, SWI** | No se usan (apuntan a FFFF) |

- **Tablas de saltos por todas partes** (`ldu #tabla` + `jmp [b,u]`); la tabla suele ir justo antes
  de la primera rutina a la que apunta.
- **Las animaciones son «guiones»** de datos que se pasan en U (`ldu #datos` + `jmp rutina`).
- **Código en RAM:** al arrancar, el juego copia una rutina de comprobación de la ROM desde 55D1
  (banco 3) a la RAM en 1A00 y la ejecuta allí. Es el único código que corre desde RAM (el
  prototipo no lo hace).
- **Cola de órdenes:** el juego pide trabajos (textos, marcador...) con la rutina 6909 (palabra de
  orden en D) y el bucle principal los ejecuta (tabla 6188).
- **Monedas** (rutina 67B3, en la IRQ): guarda 4 frames de historia de la ranura y solo acepta el
  patrón «suelta, suelta, pulsada, pulsada» (una pulsación de 1 frame se rechaza). Tras aceptarla,
  ~12 frames de proceso. En partida la moneda entra sin sonido (7950 lo salta si `$28` = 1). El
  frontend convierte cada pulsación en un pulso de 4 frames más 3 sueltos, como un monedero real,
  con cola para las pulsaciones rápidas.
- **Invulnerabilidad (`$AD`):** contador tras un golpe (Arthur parpadea mientras vale más de 0).
  Las rutinas de colisión Arthur–enemigos (`F0FB`) y Arthur–disparos enemigos (`F530`) empiezan con
  `ldb <$AD` / `bne rts`; el modo dios usa un gancho del recompilador para saltar a ese `rts` sin el
  parpadeo.
- **Armas:** el icono del marcador se dibuja cambiando colores de la paleta (rutina 523F, orden
  08). Máximo de proyectiles en pantalla por arma (tabla 9FA9): antorcha 2, lanza 3, hacha 2, escudo
  3, daga 3.

<a id="la-placa-de-sonido"></a>
## 🔊 La placa de sonido

- Z80 a 3 MHz en modo de interrupción 1, pila en C800, IRQ 4 veces por frame.
- Lee el comando del 6809 en C800; escribe en los YM2203 con `ld (hl),reg` + `ld a,(de)` +
  `ld (bc),a` (E002/E003 para el segundo chip). No lee nunca el estado de los YM2203: el ritmo lo
  marca la IRQ periódica.
- Comandos de sonido vistos en partida: 35 moneda, 36 empezar, 3C/3D/3A músicas, 06 lanza (por el
  SSG del primer chip), FF = separador tras cada comando.
- El SSG del YM2203 va al reloj del chip (tono = 1,5 MHz / (16 × periodo)); con reloj/2 todos los
  efectos salían una octava más graves que en MAME.
- Mezcla calibrada contra MAME con los comandos 01-30 (`tests/sonidos_*.txt`): ganancia FM 0,060
  (sobre fm/8192 de cada chip) y SSG 0,42 (sobre la suma de los 3 canales, 0..1 cada uno), más un
  paso-alto de ~10 Hz.
- La música generada está afinada a La 440 Hz (comprobado sobre el espectro).

<a id="variables-de-ram"></a>
## 📌 Variables de RAM

Nombres en `src/gamevars.h`.

| Dirección | Qué es |
|---|---|
| `$02` | Modo (1 atracción, 2 partida) |
| `$05`, `$08`, `$0B`, `$0E` | Subestados de cada modo (`$05` en partida: 1 jugando, 2 game over, 3 iniciales, 4 pantalla de continuar) |
| `$10-$11` / `$12-$13` | Punteros de escritura / lectura de la cola de órdenes (0100-013F) |
| `$20` | Contador de frames |
| `$22-$23` | Créditos |
| `$26` | Partida de dos jugadores |
| `$27` | Jugador en curso |
| `$28` | 1 durante la partida |
| `$40` / `$41` | DIP switches 1 y 2 (invertidos) |
| `$57` | Dificultad (valor de la tabla de dificultad) |
| `$58-$59` / `$5A-$5B` | Scroll mínimo / máximo del nivel |
| `$5C` / `$5E` | Límites verticales (en filas de bloque) |
| `$60` | Vidas |
| `$63` | Vidas extra ya dadas |
| `$65` | Siguiente vida extra |
| `$68-$6B` | Puntuación (BCD) |
| `$6C-$6D` | Puntero al bloque actual del mapa |
| `$71` | 0 durante la intro de la princesa, 1 después |
| `$72` | Nivel (0-6) |
| `$73` | Arma: 0 antorcha, 1 lanza (la inicial), 2 hacha, 3 escudo (crucifijo en Japón), 4 daga |
| `$81` | Punto de control de la mitad alcanzado |
| `$91` | Índice de eventos por tramo |
| `$9C-$9D` / `$9E-$9F` | Cámara absoluta X / Y |
| `$AA-$AB` | Tiempo restante, en segundos |
| `$AD` | Contador de invulnerabilidad |
| `$D0-$D3` | Récord (BCD) |
| `$0440-$046F` | Copia de `$0060-$008F` del jugador que espera (se intercambian en `77EC`) |
| `$1518-$1571` | La tabla de récords del juego (ver más abajo) |

```mermaid
flowchart LR
    A["Empezar partida<br/>6C03: nivel 0, 3 vidas"] --> B["Intro de la princesa<br/>termina con clr $72 (7378)"]
    B --> C["$71 = 1<br/>6C65 prepara el nivel<br/>según $72 y $81"]
    C --> D["Fin de nivel (7543)<br/>$72 + 1, borra el punto<br/>de control (6C53)"]
    D --> C
```

- El selector de nivel del modo depuración escribe `$72` justo cuando termina la intro.
- Tras el 7.º nivel, `$72` vuelve a 0.

> [!CAUTION]
> Durante el test de RAM del arranque la memoria se llena de patrones: escribir en RAM desde fuera
> en ese momento hace fallar el test.

<a id="dip-switches"></a>
## 🎚️ DIP switches

Comprobados con la pantalla de test del propio juego. El juego los relee en cada frame (rutina
622C, guarda los valores invertidos en `$40`/`$41`). Activos a 0.

| DSW | Bits | Función |
|---|---|---|
| 1 | 0-3 | Tarifa: 0 libre, 1 4M/3C, 2 4M/1C, 3 3M/4C, 4 3M/2C, 5 3M/1C, 6 2M/5C, 7 2M/3C, 8 2M/1C, 9 1M/7C, A 1M/6C, B 1M/5C, C 1M/4C, D 1M/3C, E 1M/2C, F 1M/1C |
| 1 | 4 | Monedero al que se aplica la tarifa (1 = monedero 1); el otro queda a 1M/1C |
| 1 | 5 | Sonido en la demo: 0 = sí |
| 1 | 6 | Modo test: 0 = sí |
| 1 | 7 | Imagen girada: 0 = sí |
| 2 | 0-1 | Vidas: 3 = 3, 2 = 4, 1 = 5, 0 = 7 |
| 2 | 2 | Mueble: 0 = de pie, 1 = mesa |
| 2 | 3-4 | Vida extra: 3 = 20K 70K y cada 70K, 2 = 30K 80K y cada 80K, 1 = 20K y 80K, 0 = 30K y 80K |
| 2 | 5-6 | Dificultad: 2 = fácil, 3 = normal, 1 = difícil, 0 = muy difícil (índice de la tabla de dificultad) |
| 2 | 7 | Sin uso, salvo en makaimur (Japón A): invencibilidad, 0 = sí (lo lee en las rutinas de colisión: `lda <$41 ; bita #$80`) |

- Valores por defecto de MAME: DSW1 = DF (sonido en la demo), DSW2 = FB (de pie).
- Registro 3D00 (imagen girada): el juego escribe 1 para imagen normal y 0 para girada; el hardware
  da la vuelta a toda la imagen (180 grados). En modo mesa el juego la gira en el turno del
  jugador 2.

<a id="mapa-de-los-niveles"></a>
## 🏰 Mapa de los niveles

Lo usa el modo 16:9. Rutinas del juego: 8262/8328 (leen el mapa a un búfer en 0380-03DF) y 86B1
(copian una columna del búfer al fondo, de abajo arriba). El juego escribe cada columna nueva de 16
píxeles justo cuando el scroll pasa por un múltiplo de 16, a 257 píxeles del borde izquierdo: fuera
de pantalla solo hay escenario correcto a la izquierda.

```mermaid
flowchart LR
    P["$6C-$6D<br/>bloque actual"] --> B2["Banco 2: cuadrícula de bloques<br/>256×256 (32 de ancho)"]
    B2 -->|"4200 + bloque × 2"| B0["Banco 0: 8×8 metatiles<br/>de 32×32, por columnas"]
    B0 --> B1["Banco 1: metatile de 8 bytes<br/>4 tiles de 16×16 + atributos"]
```

- **`$6C-$6D`:** puntero al bloque actual (página 4000; bits 0-4 la columna de bloque, bits 5-8 la
  fila). Avanza cuando el scroll pasa de 239 en 256: X absoluta del borde izquierdo =
  256 × (ptr & 0x1F) + ((sx + 17) & 255) − 17.
- **Banco 2:** cuadrícula de bloques de 256×256 (32 de ancho, filas de 0x20 bytes); en
  4200 + bloque × 2, la dirección de sus metatiles.
- **Banco 0:** 4000 + bloque × 0x40: 8×8 metatiles de 32×32, por columnas.
- **Banco 1:** metatile de 8 bytes: códigos de los tiles (columna izquierda arriba y abajo, derecha
  arriba y abajo) y luego sus atributos en el mismo orden.
- **Fila del búfer** para la fila r del mapa de vídeo: j = (`$064E` & 0x10) + 31 − r (+32 para las
  filas de antes del cruce si la pantalla pasa por la fila 31); j / 16 − 1 es la fila de bloque
  relativa a `$6C-$6D`.
- Coincide con la pantalla en los 7 niveles de las versiones normales y piratas; el prototipo
  guarda el mapa de otra forma.
- **Límites del nivel:** `$58-$59` scroll mínimo (avanza con la partida), `$5A-$5B` scroll máximo
  (borde izquierdo de la última pantalla), `$5C`/`$5E` límites verticales. Fuera de esos límites el
  mapa tiene trozos de otros niveles.
- **Dónde está cada nivel** (X en píxeles): 1, 0-3583; 2, 3584-7167; 3, 0-3583; 4, 3584-6655;
  5, 6656-7423; 6, 7424-7935; 7, 7936-8191. Los que comparten X van en filas de bloques distintas.
- **Restos en el mapa:** en la primera columna del nivel 2 hay medio arbusto del 1, y en el 6 el piso
  alto de la derecha acaba dos tiles antes de la pared. La recreativa es así; el 16:9 lo retoca en el
  modo JUGABLES ([video_map_fix](DEVELOPMENT.es.md#el-runtime)).
- **Tiles animados:** el juego cambia el código del tile en la RAM de vídeo (casa del nivel 2:
  F0→F6, F8→FE...); el mapa de la ROM tiene el fotograma base.

### Objetos y sprites

- **Objetos** (enemigos, etc.): X absoluta en −10,x e Y en −7,x (16 bits). El juego los mantiene
  vivos entre −64 y +320 píxeles de la cámara (E2D5). Cada tipo de enemigo tiene su propia forma de
  nacer, casi siempre a 256 píxeles de la cámara; algunos generadores los colocan respecto a la
  cámara (EB43-EB6F: `ldd ,u++ / addd <$9c / std -10,y`).
- **Lista de sprites** (rutina F841): X de pantalla = (X + ancla − cámara) AND 0x1FF; el bit 8 va al
  bit 0 del atributo y la placa lo dibuja como X − 256. Así que un objeto a 256-299 píxeles (bit 8
  a 1 y byte bajo 0-43) está en la lista aunque no se vea; uno a la izquierda tiene el bit 8 a 1 y
  un byte bajo alto.

> [!IMPORTANT]
> El juego solo mete en la lista lo que da por visible (rutina 8E41, `-15,x`). Esa marca no es solo
> para dibujar: también la leen las rutinas de choques (F0FB, F530...) y varios enemigos, así que a
> un objeto «no visible» no se le puede dar.

- **Límite izquierdo del scroll** (rutina EEE6): `$58` = posición más lejana de la cámara − 256. La
  cámara nunca puede volver más de una pantalla.

> [!TIP]
> Para investigar lecturas y escrituras de memoria: compila `runtime.c` con `-DGNG_WRLOG` y rellena
> `wr_log` / `rd_log` (`dbg_pc` da el bloque de código que se está ejecutando).

<a id="la-tabla-de-records-del-juego"></a>
## 🏆 La tabla de récords del juego

- **`$1518-$152B`** (gngprot: `$1508`): 10 punteros big-endian, en orden de puesto.
- **`$152C-$1571`:** 10 entradas de 7 bytes: puntos en BCD (4 bytes; 00 01 00 00 = 10.000) y 3
  caracteres ASCII. Por defecto: Yuk, Fum, Mik, Tom, Tan, Kei, Rum, May, Oot, Hor, todas con
  10.000.
- La tabla solo está en RAM, así que se pierde al apagar la placa.

Al terminar una partida que entra en la tabla:

```mermaid
flowchart LR
    A["Game over"] --> B["Sustituye la última entrada<br/>y rehace los punteros"]
    B --> C["Pantalla INITIAL<br/>nombre «...»; cada letra<br/>se escribe al momento"]
    C --> D["¿Continuar?"]
    D -->|no| E["$02 = 1 (demo)"]
```

---

<div align="center">
<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · **🔌 Hardware**</sub>
</div>
