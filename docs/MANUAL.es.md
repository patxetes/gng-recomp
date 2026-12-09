# Manual de uso

**[Read in English](MANUAL.md)** · [Volver al README](../README.es.md)

- [Controles](#controles)
- [El menú de configuración](#el-menú-de-configuración)
- [Dos jugadores](#dos-jugadores)
- [Cambiar de versión](#cambiar-de-versión)
- [Vídeo](#vídeo)
- [Sonido](#sonido)
- [Puntuaciones](#puntuaciones)
- [Modo depuración](#modo-depuración)
- [Pantalla de carga personalizada](#pantalla-de-carga-personalizada)

El menú sale en castellano, inglés o ruso (Tab > SISTEMA > IDIOMA). La primera vez
se usa el idioma del sistema. Los textos del propio juego (marcador, GAME
OVER...) son los de la placa original.

## Controles

Controles de serie. Todos los de los jugadores se pueden cambiar en
**Tab > SISTEMA > CONTROLES**.

| Acción | Jugador 1: teclado | Jugador 2: teclado | Mando (uno por jugador) |
|---|---|---|---|
| Echar moneda | 5 | 6 | Select / Back |
| Empezar | 1 | 2 | Start |
| Moverse | flechas | U H J K | cruceta o stick |
| Disparar | Ctrl izquierdo o Z | A | X o B |
| Saltar | Alt izquierdo o X | S | A |

El primer mando que conectes es el del jugador 1 y el segundo, el del jugador 2.

Teclas del port (fijas, no se pueden asignar a los jugadores):

| Acción | Tecla |
|---|---|
| Menú de configuración | Tab (mando: Select+Start, o el botón central) |
| Pausa | P |
| Sonido sí / no | M |
| Aspecto: 4:3 de recreativa / píxel cuadrado | F2 |
| Reiniciar la placa | F3 |
| Formato: 4:3 / 16:9 | F4 |
| Pantalla completa | F11 |
| Captura de pantalla | F12 o Impr Pant |
| Grabar la partida / parar | F9 |
| Ver la última grabación / parar | F10 |
| Salir | Esc (pregunta antes: Esc o Intro otra vez para salir) |

Las **capturas** se guardan en PNG en la carpeta `capturas`, junto a la
configuración (`~/.config/gng-recomp`, en Windows `%APPDATA%\gng-recomp`), a
la resolución de la placa (256×224, o 342×224 en 16:9), sin el menú, el panel
ni los filtros.

Las **grabaciones** (también en el menú **ESTADOS Y GRABACIONES**: GRABAR, y VER, que con ◄ ► elige cualquier grabación, de la más nueva a la más vieja, con su versión y duración) guardan lo
que entra en la placa en cada frame, no un vídeo: el port hace exactamente lo
mismo que la placa, así que al volver a meter esas entradas sale la misma
partida, píxel a píxel. Los ficheros (`.gnginp`, en la carpeta `grabaciones`)
ocupan unos pocos KB por minuto y se pueden compartir; `gng fichero.gnginp`
reproduce uno. Se puede empezar a grabar en cualquier momento, y los trucos
que se usen quedan grabados. Reiniciar la placa, cargar un estado o cambiar de
versión termina la grabación. Cuando acaba (o se para con F10) sigues jugando
tú desde ese punto. Las partidas vistas desde una grabación no entran en la
tabla de puntuaciones. Mientras se graba o se reproduce, un contador arriba a la
derecha muestra el tiempo de juego y el número de frame (**F**) dentro de la
grabación; es el mismo al grabar y al verla, así que «F 4980» (con P para
pausar justo ahí) señala el momento exacto de un fallo.

Cada grabación guarda también una pequeña ficha: la fecha, los filtros que se
usaban al empezar (16:9 o 4:3, aspecto, scanlines, CRT, curvatura) y el
resumen de la partida (trucos usados, si iba con el procesador rápido, nivel
máximo alcanzado y puntos). VER muestra parte del resumen junto a la duración:
**N** y el nivel máximo, **T** si se usaron trucos y **R** si iba con el
procesador rápido.

**Exportar a vídeo.** En **ESTADOS Y GRABACIONES**, **EXPORTAR** convierte a
MP4 la grabación elegida en VER: 1080p a 59,637 imágenes por segundo, con su
sonido. El juego se queda en pausa mientras tanto, con una barra de progreso
(Esc cancela), y al acabar vuelve donde estabas. **CON FILTROS** decide si el
vídeo lleva los filtros que se usaban al grabar o la imagen limpia de la placa.
Los vídeos van a la carpeta `videos`, junto a la configuración, y llevan el
resumen en sus metadatos.

Con filtros la exportación es bastante más lenta (con CRT y curvatura puede
tardar tanto como la partida, porque cada imagen se calcula a 1080p) y el
vídeo ocupa más, porque las scanlines son mucho detalle fino para el
compresor. Como referencia, una partida de 6 minutos ronda los 450 MB con
filtros y los 230 MB sin ellos. Hace falta tener **ffmpeg** instalado; sin él se
guardan las imágenes (PNG) y el sonido (WAV) en una carpeta, para montarlos
después. También desde la consola, sin abrir la ventana:

```
gng --exportar fichero.gnginp [salida.mp4] [--sin-filtros]
```

Mientras se ve una grabación (con el menú cerrado), el port funciona como un
reproductor:

| Tecla | Mando | Acción |
|---|---|---|
| ◄ / ► | Cruceta | Velocidad: REW x8, x4, x2, x1, y x0,5, x1, FFWD x1,5, x2, x4, x8 (fuera de x1 no suena) |
| P | X | Pausa; en pausa, ◄ / ► van un fotograma atrás / adelante |
| ▲ / ▼ | Cruceta | Saltar 10 segundos adelante / atrás |
| G | | Ir a un frame (escribe `4980`) o a un tiempo (`1:23`) y pulsa Intro |
| F10 | | Tomar el control: sigues jugando tú desde ese punto |

La velocidad, o la pausa, sale debajo del contador. Rebobinando se llega como
mucho al principio de la grabación. Una grabación solo se reproduce en la versión del port
con la que se hizo.

Con el menú abierto el juego se para. Flechas o cruceta para moverse, Intro o A
para entrar o cambiar, Esc o B para volver, Tab, Start o el botón central para
cerrar. En el mando, la moneda (Select) y empezar cuentan al soltar el botón,
así que pulsar Select+Start para abrir el menú no mete moneda.

## El menú de configuración

| Entrada | Qué contiene |
|---|---|
| **VERSIÓN** | Elegir entre las versiones que hayas compilado. Ver [Cambiar de versión](#cambiar-de-versión) |
| **PARTIDA** | Los DIP switches de la placa (vidas, dificultad, vida extra, tarifa, sonido en la demo, mueble, imagen girada, modo test) y la **DEPURACIÓN** (modo depuración). **R** (o el botón Y del mando) los deja como de fábrica |
| **SISTEMA** | Lo que añade el port: **SONIDO**, **VÍDEO**, **CONTROLES**, **PROCESADOR**, **IDIOMA** e **INICIO RÁPIDO** (desactivado de serie: EMPEZAR, o A en la pantalla de la demo, mete la moneda si no hay créditos) |
| **PUNTUACIONES** | Las 10 mejores de cada versión |
| **REINICIAR LA PLACA** | Como apagar y encender la máquina |
| **SALIR DEL JUEGO** | |

Todo se guarda solo. Vidas, vida extra y dificultad se notan en la siguiente
partida.

- **PROCESADOR:** ORIGINAL va a la velocidad de la placa real, ralentizaciones
  incluidas. RÁPIDO va al doble, sin ralentizaciones (las partidas jugadas así
  se marcan en las puntuaciones).
- **Solo en la japonesa A:** esa revisión tiene un interruptor de invencibilidad
  de fábrica, que aparece como PARTIDA > INVENCIBLE solo con esa versión.

### Cambiar los controles

En **SISTEMA > CONTROLES** eliges el jugador (1 o 2), te pones sobre una acción y
pulsas Intro; luego pulsas la tecla o el botón del mando que quieras.

- La nueva **sustituye** a la anterior. Teclas y botones van por separado:
  cambiar la tecla no quita el botón, y al revés.
- Supr o Retroceso borran la acción; Esc cancela.
- **Cada tecla hace una sola cosa.** Si eliges una que ya usaba otra acción (o
  el otro jugador), se le quita a esa, y esa acción muestra «-» hasta que le des
  otra. Por ejemplo, para poner W A S D al jugador 2 hay que darle después otras
  teclas para disparar y saltar, porque eran la A y la S.
- **VALORES POR DEFECTO** devuelve las teclas de la tabla de arriba a ese jugador.

## Dos jugadores

En la recreativa de pie (lo normal) los dos jugadores comparten los mandos y
juegan **por turnos**: cuando le toca al jugador 2, valen tanto sus controles como
los del jugador 1. Con la placa en modo **mesa** (PARTIDA > MUEBLE) cada jugador
usa solo los suyos, como en la mesa de bar original, y en el turno del jugador 2
la placa da la vuelta a la imagen para que la vea derecha desde su lado.

## Cambiar de versión

En **VERSIÓN** puedes elegir cualquiera de las versiones que hayas compilado (ver
la [guía de ROMs](../roms/README.es.md)).

- **Fuera de partida**, la placa se reinicia con la versión nueva.
- **En plena partida**, el cambio queda pendiente («CAMBIARÁ AL MORIR O PASAR DE
  NIVEL») y se hace en el siguiente momento natural: cuando Arthur pierde una
  vida o cuando terminas el nivel. La otra versión se arranca rápido por detrás y
  se restauran nivel, punto de control, vidas, puntuación, arma y vidas extra ya
  ganadas: sigues en el mismo sitio.
- Si pierdes la última vida antes, o la partida es de dos jugadores, el cambio se
  hace al acabar la partida.
- Volver a elegir la versión actual cancela el cambio. Reiniciar la placa con un
  cambio pendiente arranca ya la versión elegida.

## Vídeo

**SISTEMA > VÍDEO:**

| Opción | Valores |
|---|---|
| **FORMATO** (F4) | **4:3**, como el monitor de la recreativa, o **16:9**, con 43 píxeles más de escenario a cada lado |
| **ASPECTO** (F2) | **4:3 ARCADE**: la imagen estirada como en la pantalla de la máquina; **PÍXEL CUADRADO** |
| **SCANLINES** | NO, SUAVES, MARCADAS |
| **MONITOR CRT** | NO, SUAVE, FUERTE: máscara de ranura y resplandor; las scanlines pasan a ser el haz de un tubo, más grueso donde la imagen es más brillante |
| **CURVATURA** | NO, BAJA, MEDIA, ALTA: el cristal abombado de un tubo |
| **PANT.COMPLETA** (F11) | |
| **VSYNC** | Experimental. Sincroniza la imagen con el monitor para evitar cortes. La placa va a 59,637 Hz, así que en un monitor de 60 Hz de vez en cuando se repite un frame; en uno de 120/144 Hz cada frame se ve varias veces. El juego mantiene su velocidad siguiendo al sonido |

La ventana se ensancha o se estrecha al cambiar entre 4:3 y 16:9.

**Sobre el 16:9.** El escenario de más a la derecha se lee del mapa del nivel en
la ROM, porque el juego solo dibuja cada columna nueva justo antes de que entre;
a la izquierda es lo que el juego acaba de dibujar. En cada frame se comprueba
que las dos cosas coinciden. En pantallas fijas, o con el prototipo (que guarda
sus mapas de otra forma), los márgenes quedan en negro. En 16:9 se le dice al
juego que los objetos hasta 43 píxeles más allá de cada borde son visibles, así
que los enemigos se ven venir por los márgenes; eso puede cambiar un poco la
partida, porque algunos enemigos empiezan a actuar algo antes. Poniendo
`ampliado_como_la_placa = 1` en `gng.cfg` se desactiva.

El 16:9 enseña zonas de los niveles que el original nunca mostraba, así que
alguna vez puede verse algo raro: un enemigo que espera fuera de la pantalla su
momento puede verse en un margen antes de actuar, una zona del fondo puede verse
distinta en el borde (el juego redibuja parte de ella al avanzar) y donde se
acaba el nivel el margen queda en negro. Con píxeles cuadrados la imagen es más
estrecha y los márgenes no llegan a llenar una pantalla 16:9.

**Sobre el CRT y la curvatura.** Con MONITOR CRT o CURVATURA la imagen la genera
el procesador al tamaño de tu pantalla, usando varios núcleos; cualquier equipo
de los últimos años va sobrado. Se ve mejor a pantalla completa o en ventanas
grandes.

## Sonido

**SISTEMA > SONIDO:** volumen, silencio, salida y calidad.

- **SALIDA:** MONO (un altavoz, como la placa), ESTÉREO (por defecto) o ESTÉREO
  AMPLIO. La placa tiene un solo altavoz; en estéreo se reparten sus 12 voces: la
  música va en las 6 voces FM (melodía y bajo al centro, el resto a los lados) y
  los efectos en las voces SSG (las de un chip algo a la izquierda y las del otro
  algo a la derecha).
- **CALIDAD:** ALTA (por defecto) pasa de los 20,8 kHz de los chips a 48 kHz con
  un filtro sinc que quita los agudos metálicos de la interpolación lineal;
  NORMAL es la interpolación lineal.

## Puntuaciones

El juego original tiene su propia tabla de récords (la BEST RANKING que sale en
la demo). Funciona como en la recreativa: empieza de cero cada vez que arrancas
el juego, y si entras en ella pones tus iniciales.

Aparte, el port lleva un **histórico** que no se borra: las 10 mejores de cada
versión. No tienes que hacer nada. Al terminar una partida, si tu puntuación
entra en ese top 10 se guarda en silencio, con la fase a la que llegaste, la
fecha y las iniciales que pusiste en el juego (o las últimas que usaste, si esta
vez no entraste en la tabla del juego).

**Tab > PUNTUACIONES** las enseña versión a versión (izquierda/derecha para
cambiar, o TODAS). Cada puntuación lleva marcas si la partida no fue «limpia» (y
sale en gris si hubo trucos):

| Marca | Significa |
|---|---|
| **T** | Trucos: modo depuración (vidas infinitas, tiempo parado, modo dios, nivel inicial), cambio de arma o cargar un estado guardado |
| **R** | Se jugó con el procesador RÁPIDO (sin ralentizaciones) |
| **V** | Se cambió de versión durante la partida, así que la puntuación mezcla dos versiones; se guarda en la que estabas al terminar |

Cada game over se apunta en cuanto sale la pantalla de continuar, así que salir
o reiniciar durante la cuenta atrás no la pierde. No se apunta si reinicias la
placa o sales del juego antes de ese momento.

El histórico está en `~/.config/gng-recomp/puntuaciones.txt`. Cada línea va
**firmada**: si se cambia a mano una puntuación o se añade una inventada, la
firma deja de cuadrar y el juego la ignora (avisa en la terminal). Borrar líneas
sí se puede. Como el código es público no es infalible; solo evita que baste con
abrir el fichero y cambiar un número.

## Modo depuración

Desactivado por defecto, como en la máquina original. Se activa en
**PARTIDA > DEPURACIÓN**; solo entonces funcionan estas teclas (al
desactivarlo se quitan los trucos que hubiera):

| Tecla | Acción |
|---|---|
| F1 | Panel de depuración |
| L | Vidas infinitas |
| T | Parar el tiempo |
| G | Modo dios: los enemigos y sus disparos no hacen daño (el agua, los fosos y el tiempo sí) |
| W | Cambiar de arma en plena partida |
| + / − (o RePág / AvPág) | Nivel de la siguiente partida (se aplica tras la intro de la princesa) |
| F5 / F7 | Guardar / cargar estado en la ranura elegida (10 por versión) |
| F6 / Mayús+F6 | Ranura siguiente / anterior (también en ESTADOS Y GRABACIONES > RANURA, que dice si está vacía o cuándo se guardó; Intro carga esa ranura) |

Con mando: **LB** vidas infinitas, **RB** parar el tiempo, **LT** modo dios y
**RT** cambiar de arma (los botones asignados a una acción del juego no
cuentan). El menú tiene además una página **DEPURACIÓN** (Select+Start) con todo
esto y el nivel inicial, y la sección de estados de **ESTADOS Y GRABACIONES**,
para hacerlo todo sin teclado. En **DEPURACIÓN > BOTONES DEL MANDO** cada acción (panel, vidas,
tiempo, dios, arma, guardar, cargar) puede ir en cualquier botón o gatillo
libre, también los traseros, o en ninguno: Intro y después el botón; el mismo
otra vez la deja sin ninguno.

Las puntuaciones de las partidas en las que se usen se marcan con **T**.

## Pantalla de carga personalizada

Pon una imagen PNG en `~/.config/gng-recomp/pantalla_carga.png` (el instalador
la copia ahí si se lo indicas). Se ve de fondo mientras la placa arranca, con el
texto de carga, la versión y la barra de progreso abajo, sobre una franja
oscurecida para que se lean.

- Vale cualquier tamaño: se escala para que quepa entera, sin deformarla.
- Lo ideal es **256×224** (la pantalla de la recreativa), o **342×224** si juegas
  en 16:9, para que la imagen ocupe también los laterales.
- Borra el fichero para volver a la pantalla de carga normal.
