# Hardware de Ghosts'n Goblins (Capcom, 1985)

Notas de referencia para el port. Fuente principal: el driver de MAME
`src/mame/capcom/gng.cpp`. Lo marcado con ⚠ está escrito de memoria y hay que
confirmarlo leyendo ese fichero antes de dar nada por bueno.

## Placa

| Componente      | Detalle                                   |
|-----------------|-------------------------------------------|
| CPU principal   | Motorola 6809 a 1,5 MHz                   |
| CPU de sonido   | Zilog Z80 a 3 MHz                         |
| Sonido          | 2 × Yamaha YM2203 (FM + SSG)              |
| Pantalla        | 256×224 visibles, horizontal, ~60 Hz      |

## Gráficos (confirmado: el extractor los decodifica bien)

| Capa      | ROMs           | Tamaño | Bits/píxel | Cantidad | Transparente |
|-----------|----------------|--------|------------|----------|--------------|
| Texto     | gg1            | 8×8    | 2          | 1024     | color 3      |
| Fondo     | gg6–gg11       | 16×16  | 3          | 1024     | (opaco*)     |
| Sprites   | gg12–gg17      | 16×16  | 4          | 1024 (768 usados) | color 15 |

\* Tiles del fondo con el bit 3 del atributo: sus colores 0 y 6 quedan detrás
de los sprites y el resto por delante (confirmado con capturas).

La **paleta no está en ROM**: la CPU la escribe en RAM. 256 colores de 12 bits:
byte en 0x3800+i = RRRRGGGG, byte en 0x3900+i = BBBBxxxx (confirmado con el código
recompilado; MAME llama "palette" a la mitad de 0x3900 y "palette_ext" a la de 0x3800).

Los **sprites van con un frame de retraso**: en cada vblank la placa copia
0x1e00-0x1fff a un búfer y dibuja desde él.

El render de `tools/render_frame.py` coincide con MAME en todos los píxeles
salvo los sprites en movimiento (por ese frame de retraso).

## Mapa de memoria de la CPU principal (6809) ⚠

| Dirección     | Uso                                              |
|---------------|--------------------------------------------------|
| 0000-1dff     | RAM de trabajo                                   |
| 1e00-1fff     | RAM de sprites                                   |
| 2000-27ff     | RAM de vídeo de la capa de texto                 |
| 2800-2fff     | RAM de vídeo del fondo                           |
| 3000-3004     | Entradas: sistema, jugador 1, jugador 2, DIP 1, DIP 2 |
| 3800-39ff     | Paleta                                           |
| 3a00          | Comando para la CPU de sonido                    |
| 3b08-3b0b     | Scroll X/Y del fondo                             |
| 3c00          | Watchdog / nada                                  |
| 3d00-3d07     | Flip de pantalla, contadores de monedas          |
| 3e00          | Selector de banco                                |
| 4000-5fff     | Ventana de banco (8 KB): gg5 páginas 0-3, o gg4  |
| 6000-7fff     | ROM fija (segunda mitad de gg4)                  |
| 8000-ffff     | ROM fija (gg3), con los vectores de interrupción al final |

## Mapa de memoria de la CPU de sonido (Z80) ⚠

| Dirección     | Uso                       |
|---------------|---------------------------|
| 0000-7fff     | ROM (gg2)                 |
| c000-c7ff     | RAM                       |
| c800          | Comando recibido del 6809 |
| e000-e001     | YM2203 #1                 |
| e002-e003     | YM2203 #2                 |

## Programa principal (hallazgos del desensamblado)

- RESET -> 6000. Inicializa sprites, VRAM y scroll, pone el banco 3 y salta a 54ff.
- IRQ -> 65c4, una vez por frame: watchdog, contador de frames en $20, cambio de
  banco y despacho por una tabla de saltos según el estado del juego ($02).
- El resto de vectores (FIRQ, NMI, SWI) no se usan (apuntan a ffff).
- El juego escribe en 3e00 los valores 0 a 4: confirma las 5 páginas de banco.
- Usa muchísimo las tablas de saltos (`ldu #tabla` + `jmp [b,u]`); la tabla suele
  ir justo antes de la primera rutina a la que apunta.
- Las animaciones son "guiones" de datos que se pasan en U (`ldu #datos` + `jmp rutina`).
- Al arrancar, el juego copia una rutina de comprobación de ROM (checksum) desde
  55d1 (banco 3) a la RAM en 1a00 y la ejecuta allí. Es el único código que corre
  desde RAM: el recompilador tendrá que tratarlo aparte.
- Nuestro decodificador coincide con MAME en las 8.106 instrucciones distintas
  ejecutadas en la primera traza (demo + partida).

## Placa de sonido (implementada en src/sound.c)

- Z80 a 3 MHz en modo de interrupción 1, pila en c800, IRQ 4 veces por frame.
- Lee el comando del 6809 en c800; escribe en los YM2203 con `ld (hl),reg` +
  `ld a,(de)` + `ld (bc),a` (direcciones e002/e003 para el segundo chip).
- No lee el estado de los YM2203: el ritmo lo marca la IRQ periódica.
- DIP switches por defecto de MAME: DSW1 = 0xDF (bit 5 a 0 = sonido en la demo),
  DSW2 = 0xFB (bit 2 a 0 = mueble vertical). Son los que usa ahora el runtime.
- Comandos de sonido vistos en partida: 35 moneda, 36 empezar, 3c/3d/3a músicas,
  06 lanza (sale por el SSG del primer chip), ff = separador tras cada comando.
- El SSG del YM2203 va al reloj del chip (tono = 1,5 MHz / (16 x periodo)).
  Con reloj/2 todos los efectos salían una octava más graves que en MAME.
- Mezcla calibrada contra MAME con los comandos 01-30 (tests/sonidos_*.txt):
  GAIN_FM 0,060 (sobre fm/8192 de cada chip) y GAIN_SSG 0,42 (sobre la suma de
  los 3 canales, 0..1 cada uno), más un paso-alto de ~10 Hz. Volumen global a
  un 6-8 % del de MAME en las tres grabaciones de prueba.
- Pendiente de fidelidad: aliasing del SSG (se genera a 20,8 kHz).
- La música generada está afinada a La 440 Hz (comprobado sobre el espectro).

## Variables del juego en RAM (usadas por src/debug.c)

| Dirección | Qué es |
|---|---|
| `$02` | modo (1 atracción, 2 partida) |
| `$05`, `$08`, `$0B`, `$0E` | subestados de cada modo |
| `$22-$23` | créditos |
| `$26` | partida de 2 jugadores |
| `$28` | 1 durante la partida |
| `$40` / `$41` | DIP switches 1 y 2 (invertidos) |
| `$60` | vidas |
| `$68-$6B` | puntuación (BCD) |
| `$71` | 0 durante la intro de la princesa, 1 después |
| `$72` | nivel (0-6) |
| `$73` | arma: 0 antorcha, 1 lanza (la inicial), 2 hacha, 3 escudo, 4 daga |
| `$10-$11` / `$12-$13` | punteros de escritura / lectura de la cola de órdenes (0100-013f) |
| `$81` | punto de control de la mitad alcanzado |
| `$AA-$AB` | tiempo restante en segundos |
| `$D0-$D3` | récord (BCD) |
| `$0440-$046F` | copia de `$0060-$008F` del otro jugador (se intercambian en `77ec`) |

- Al empezar partida, `6c03` pone nivel 0 y 3 vidas; la intro termina con
  `clr <$72` (en `7378`); al acabar, `$71` pasa a 1 y `6c65` prepara el nivel
  según `$72` y `$81`. El selector de nivel escribe `$72` en ese momento.
- Al acabar un nivel (`7543`) se suma 1 a `$72` (vuelve a 0 tras el 7) y se
  borra el punto de control (`6c53`).
- ¡Cuidado! Durante el test de RAM del arranque la memoria se llena de
  patrones; escribir en RAM desde fuera en ese momento hace fallar el test.
- El icono del arma del marcador se dibuja cambiando colores de la paleta
  (rutina 523f, orden 08 de la cola). Máximo de proyectiles en pantalla por arma
  (tabla 9fa9): antorcha 2, lanza 3, hacha 2, escudo 3, daga 3.
- Cola de órdenes: el juego pide trabajos (textos, marcador...) con la rutina
  6909 (palabra de orden en D) y el bucle principal los ejecuta (tabla 6188).
- `$AD`: contador de invulnerabilidad tras un golpe (Arthur parpadea mientras
  vale más de 0). Las rutinas de colisión Arthur-enemigos (`f0fb`) y
  Arthur-proyectiles enemigos (`f530`) empiezan con `ldb <$AD` / `bne rts`.
  El modo dios usa un gancho del recompilador (HOOKS en tools/recomp.py) para
  saltar a ese `rts` sin el parpadeo. No protege del agua, fosos ni el tiempo.
- Monedas (rutina 67b3, en la IRQ): guarda 4 frames de historia de la ranura y
  solo acepta el patrón "suelta, suelta, pulsada, pulsada" (pulsación de 1
  frame = rechazada). Tras aceptar, ~12 frames de proceso. En partida la moneda
  entra sin sonido (7950 lo salta si $28 = 1) y sin mostrar el contador.
  El frontend convierte cada pulsación (por evento) en un pulso de 4 frames +
  3 sueltos, como un monedero real, con cola para pulsaciones rápidas.

## DIP switches (comprobados con la pantalla de test del juego)

El juego los relee en cada frame (rutina 622c, guarda los valores invertidos
en `$40`/`$41`). Activos a 0.

| DSW | Bits | Función |
|-----|------|---------|
| 1 | 0-3 | Tarifa: 0 libre, 1 4M/3C, 2 4M/1C, 3 3M/4C, 4 3M/2C, 5 3M/1C, 6 2M/5C, 7 2M/3C, 8 2M/1C, 9 1M/7C, A 1M/6C, B 1M/5C, C 1M/4C, D 1M/3C, E 1M/2C, F 1M/1C |
| 1 | 4 | Monedero al que se aplica la tarifa (1 = monedero 1); el otro queda a 1M/1C |
| 1 | 5 | Sonido en la demo ("ATS"): 0 = sí |
| 1 | 6 | Modo test: 0 = sí |
| 1 | 7 | Imagen girada: 0 = sí |
| 2 | 0-1 | Vidas: 3 = 3, 2 = 4, 1 = 5, 0 = 7 |
| 2 | 2 | Mueble: 0 = de pie, 1 = mesa |
| 2 | 3-4 | Vida extra: 3 = 20K 70K y cada 70K, 2 = 30K 80K y cada 80K, 1 = 20K y 80K, 0 = 30K y 80K |
| 2 | 5-6 | Dificultad ("LEVEL"): 2 = 0 fácil, 3 = 1 normal, 1 = 2 difícil, 0 = 3 muy difícil |
| 2 | 7 | Sin uso, salvo en makaimur (Japón A): invencibilidad, 0 = sí (lo lee en las rutinas de colisión: `lda <$41 ; bita #$80`) |

Registro 3d00 (imagen girada): el juego escribe 1 para imagen normal y 0 para
girada. El hardware da la vuelta a toda la imagen (180 grados).

## Mapa de los niveles en la ROM (para el modo 16:9)

Rutinas del juego: 8262/8328 (leen el mapa a un búfer en 0380-03DF) y 86b1
(copian una columna del búfer al fondo, de abajo arriba). El juego escribe
cada columna nueva de 16 píxeles justo cuando el scroll pasa por un múltiplo
de 16, a 257 píxeles del borde izquierdo: fuera de pantalla solo hay escenario
correcto a la izquierda.

- `$6C-$6D`: puntero al bloque actual (página 4000; bits 0-4 la columna de
  bloque, bits 5-8 la fila). Avanza cuando el scroll pasa de 239 en 256:
  X absoluta del borde izquierdo = 256 * (ptr & 0x1F) + ((sx + 17) & 255) - 17.
- Banco 2: cuadrícula de bloques de 256x256 (32 de ancho, filas de 0x20
  bytes); en 4200 + bloque*2, la dirección de sus metatiles.
- Banco 0: 4000 + bloque*0x40: 8x8 metatiles de 32x32, por columnas.
- Banco 1: metatile de 8 bytes: códigos de los tiles (columna izquierda arriba
  y abajo, derecha arriba y abajo) y luego sus atributos en el mismo orden.
- Fila del búfer para la fila r del mapa de vídeo: j = ($064E & 0x10) + 31 - r
  (+32 para las filas de antes del cruce si la pantalla pasa por la fila 31);
  j / 16 - 1 es la fila de bloque relativa a `$6C-$6D`.
- Coincide con la pantalla en los 7 niveles de las versiones normales y
  piratas; el prototipo guarda el mapa de otra forma.

Límites del nivel: `$58-$59` scroll mínimo (avanza con la partida),
`$5A-$5B` scroll máximo (borde izquierdo de la última pantalla), `$5C`/`$5E`
límites verticales (en filas de bloque). Cámara absoluta: `$9C-$9D` (X) y
`$9E-$9F` (Y). Fuera de [$58 al dibujar la pantalla, $5A + 256) el mapa tiene
trozos de otros niveles.

Objetos (enemigos, etc.): X absoluta en -10,x e Y en -7,x (16 bits). El juego
los mantiene vivos hasta 64-128 píxeles fuera de pantalla (e2d5, 8f62). Los
generadores colocan los enemigos nuevos respecto a la cámara (eb43-eb6f: `ldd
,u++ / addd <$9c / std -10,y`); esa instrucción está en las 14 versiones
(gngb eb51), pero se usa poco: cada tipo de enemigo tiene su propia forma de
nacer, casi siempre a 256 píxeles de la cámara.

Lista de sprites (rutina f841): X de pantalla = (X + ancla - cámara) AND 0x1FF;
el bit 8 va al bit 0 del atributo. La placa dibuja ese bit como X - 256, así
que un objeto a 256-299 píxeles (bit 8 y byte bajo 0-43) está en la lista
aunque no se vea; uno a la izquierda tiene bit 8 y byte bajo alto. El juego
mantiene activos los objetos entre -64 y +320 píxeles de la cámara (e2d5).

Tiles animados: el juego cambia el código del tile en vídeo (casa del nivel 2:
f0→f6, f8→fe...); el mapa de la ROM tiene el fotograma base.

Para investigar escrituras y lecturas de memoria: compilar runtime.c con
`-DGNG_WRLOG` y poner funciones en `wr_log` / `rd_log` (dbg_pc da el bloque
de código que se está ejecutando).

## Tabla de récords del juego (BEST RANKING)

- $1518-$152B (gngprot: $1508): 10 punteros big-endian, en orden de puesto.
- $152C-$1571: 10 entradas de 7 bytes: puntos en BCD (4 bytes, 00 01 00 00 =
  10.000) y 3 caracteres ASCII. Por defecto: Yuk, Fum, Mik, Tom, Tan, Kei,
  Rum, May, Oot, Hor, todas con 10.000.
- Al terminar una partida que entra en la tabla, el juego sustituye la
  última entrada, rehace los punteros y pone el nombre "..." mientras se
  escriben las iniciales (pantalla INITIAL, con letras, minúsculas y signos).
  Después viene la pregunta de continuar y, si no se continúa, `$02` pasa a 1.
