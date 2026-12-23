<div align="center">

# 🎮 Manual de uso

**Controles, menú, vídeo, grabaciones y todo lo que añade el port**

<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · **🎮 Manual** · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · [🔌 Hardware](HARDWARE.es.md) · [Read in English](MANUAL.md)</sub>

</div>

El juego es la recreativa tal cual; el port solo añade cosas alrededor. Este manual explica cómo se
juega y qué hace cada opción del menú.

El menú sale en inglés, castellano o ruso (Tab > SISTEMA > IDIOMA); la primera vez se usa el
idioma del sistema, o el inglés si no es ninguno de ellos. Los textos del propio juego (marcador,
GAME OVER...) son los de la placa original.

- [🕹️ Controles](#controles)
- [☰ El menú de configuración](#el-menu)
- [👥 Dos jugadores](#dos-jugadores)
- [🔀 Cambiar de versión](#cambiar-de-version)
- [🖥️ Vídeo](#video)
- [🔊 Sonido](#sonido)
- [⏺️ Grabaciones, vídeos y capturas](#grabaciones)
- [🏆 Puntuaciones](#puntuaciones)
- [🐞 Modo depuración](#modo-depuracion)
- [⏳ Pantalla de carga personalizada](#pantalla-de-carga-personalizada)

<a id="controles"></a>
## 🕹️ Controles

Estos son los controles de serie. Los de los jugadores se pueden cambiar en
**Tab > SISTEMA > CONTROLES**.

| Acción | Jugador 1: teclado | Jugador 2: teclado | Mando (uno por jugador) |
|---|---|---|---|
| 🪙 Echar moneda | 5 | 6 | Select / Back |
| ▶️ Empezar | 1 | 2 | Start |
| ✥ Moverse | flechas | U H J K | cruceta o stick |
| 🗡️ Disparar | Ctrl izquierdo o Z | A | X o B |
| ⤴️ Saltar | Alt izquierdo o X | S | A |

El primer mando que conectes es el del jugador 1 y el segundo, el del jugador 2.

Las teclas del port son fijas y no se pueden asignar a los jugadores:

| Acción | Tecla |
|---|---|
| Menú de configuración | Tab (mando: Select+Start, o el botón central) |
| Pausa | P |
| Sonido sí / no | M |
| Aspecto: 4:3 de recreativa / píxel cuadrado | F2 |
| Reiniciar la placa | F3 |
| Formato: 4:3 / 16:9 | F4 |
| Grabar la partida / parar | F9 |
| Ver la última grabación / parar | F10 |
| Pantalla completa | F11 |
| Captura de pantalla | Mayús+F12 |
| Salir | Esc (pregunta antes: Esc o Intro otra vez para salir) |

> [!NOTE]
> En el mando, la moneda (Select) y empezar cuentan **al soltar el botón**. Así, pulsar
> Select+Start para abrir el menú no mete una moneda.

<a id="cambiar-los-controles"></a>
### Cambiar los controles

1. En **SISTEMA > CONTROLES**, elige el jugador (1 o 2).
2. Ponte sobre una acción y pulsa Intro.
3. Pulsa la tecla o el botón del mando que quieras.

- La nueva **sustituye** a la anterior. Teclas y botones van por separado: cambiar la tecla no
  quita el botón, y al revés.
- Supr o Retroceso borran la acción; Esc cancela.
- **VALORES POR DEFECTO** devuelve a ese jugador las teclas de la tabla de arriba.

> [!IMPORTANT]
> **Cada tecla hace una sola cosa.** Si eliges una que ya usaba otra acción (o el otro jugador), se
> le quita a esa, que muestra «-» hasta que le des otra. Por ejemplo, para poner W A S D al
> jugador 2 hay que darle después otras teclas para disparar y saltar, porque eran la A y la S.

<a id="el-menu"></a>
## ☰ El menú de configuración

Con el menú abierto el juego se para. Flechas, cruceta o stick izquierdo para moverse (la flecha
derecha también entra en los submenús), Intro o A para entrar o cambiar, Esc o B para volver, y
Tab, Start o el botón central para cerrar.

| Entrada | Qué contiene |
|---|---|
| **VERSIÓN** | Elegir entre las versiones que tengas. Ver [Cambiar de versión](#cambiar-de-version) |
| **PARTIDA** | Los DIP switches de la placa (vidas, dificultad, vida extra, tarifa, sonido en la demo, mueble, imagen girada, modo test) y la **DEPURACIÓN**. **R** (o el botón Y del mando) los deja como de fábrica |
| **SISTEMA** | Lo que añade el port: **SONIDO**, **VÍDEO**, **CONTROLES**, **PROCESADOR**, **IDIOMA** e **INICIO RÁPIDO** |
| **ESTADOS Y GRABACIONES** | Ranura de los estados guardados, GUARDAR y CARGAR; GRABAR, VER, EXPORTAR y CON FILTROS para las grabaciones, y cuántas hay |
| **PUNTUACIONES** | Las 10 mejores de cada versión |
| **ACERCA DE** | Versión del port y web del proyecto (Intro la abre en el navegador). También dice qué tipo tienes: **NORMAL**, con el juego dentro, o **MOTOR**, que lo construye con tus ROMs |
| **REINICIAR LA PLACA** | Como apagar y encender la máquina |
| **SALIR DEL JUEGO** | |

Todo se guarda solo. Vidas, vida extra y dificultad se notan en la siguiente partida.

| Opción | Qué hace |
|---|---|
| **PROCESADOR** | ORIGINAL funciona como el de la placa real, que en los momentos con más enemigos llega algo justo. RÁPIDO tiene el doble de potencia y va siempre sobrado. El juego va a la misma velocidad con los dos y la diferencia apenas se nota; las partidas jugadas con RÁPIDO llevan una R en las puntuaciones, solo como información |
| **INICIO RÁPIDO** | Desactivado de serie. Si lo activas, EMPEZAR (o A en la pantalla de la demo) mete la moneda si no hay créditos |
| **INVENCIBLE** | Solo en la japonesa A: esa revisión trae un interruptor de invencibilidad de fábrica, que aparece en PARTIDA solo con esa versión |

<a id="dos-jugadores"></a>
## 👥 Dos jugadores

| Mueble (PARTIDA > MUEBLE) | Cómo se juega |
|---|---|
| **De pie** (lo normal) | Los dos jugadores comparten los mandos y juegan **por turnos**: cuando le toca al jugador 2, valen tanto sus controles como los del jugador 1 |
| **Mesa** | Cada jugador usa solo los suyos, como en la mesa de bar original, y en el turno del jugador 2 la placa da la vuelta a la imagen para que la vea derecha desde su lado |

<a id="cambiar-de-version"></a>
## 🔀 Cambiar de versión

En **VERSIÓN** puedes elegir cualquiera de las versiones que tengas (ver la
[guía de ROMs](../roms/README.es.md)). Con el motor, para añadir una dejas su zip o 7z en la carpeta
`roms` y vuelves a abrir el juego; la primera vez que la eliges hay una pausa corta mientras se
compila.

```mermaid
flowchart TD
    A["Eliges otra versión"] --> B{"¿Hay partida en curso?"}
    B -->|no| C["La placa se reinicia con la versión nueva"]
    B -->|sí| D["Queda pendiente:<br/>CAMBIARÁ AL MORIR O PASAR DE NIVEL"]
    D -->|pierdes una vida o acabas el nivel| E["Arranca la otra versión por detrás<br/>y sigues en el mismo sitio"]
    D -->|última vida o partida de dos jugadores| F["Se cambia al acabar la partida"]
```

- Al cambiar en plena partida se restauran nivel, punto de control, vidas, puntuación, arma y vidas
  extra ya ganadas.
- Volver a elegir la versión actual cancela el cambio.
- Reiniciar la placa con un cambio pendiente arranca ya la versión elegida.

<a id="video"></a>
## 🖥️ Vídeo

**SISTEMA > VÍDEO:**

| Opción | Valores |
|---|---|
| **FORMATO** (F4) | **4:3**, como el monitor de la recreativa, o **16:9**, con 43 píxeles más de escenario a cada lado |
| **MÁRGENES** | Solo en 16:9. **PLACA**: el fondo ampliado, pero los enemigos solo aparecen en la pantalla original (la partida exacta). **A**: todos los enemigos se ven llegar por los márgenes, con algún fallo (Big Man flotando). **B**: con los fallos corregidos (suelo y paredes de los márgenes al día; los enemigos que esperan quietos fuera de la vista no se ven hasta que se mueven), así que alguno, sobre todo los quietos como plantas o calaveras, aparece de golpe. En A y en B, en el tope izquierdo de cada tramo la cámara puede retroceder el ancho del margen, para llegar a lo que se ve en él (una escalera, por ejemplo), aunque nunca más atrás de donde empieza el nivel o el punto de control. |
| **ASPECTO** (F2) | **4:3 ARCADE**: la imagen estirada como en la pantalla de la máquina; **PÍXEL CUADRADO** |
| **SCANLINES** | NO, SUAVES, MARCADAS |
| **MONITOR CRT** | NO, SUAVE, FUERTE: máscara de ranura y resplandor; las scanlines pasan a ser el haz de un tubo, más grueso donde la imagen es más brillante |
| **CURVATURA** | NO, BAJA, MEDIA, ALTA: el cristal abombado de un tubo |
| **PANT.COMPLETA** (F11) | |
| **VSYNC** | Sincroniza la imagen con el monitor para evitar cortes. La placa va a 59,637 Hz, así que en un monitor de 60 Hz de vez en cuando se repite un frame; en uno de 120/144 Hz cada frame se ve varias veces. El juego mantiene su velocidad siguiendo al sonido |

La ventana se ensancha o se estrecha al cambiar entre 4:3 y 16:9.

### Sobre el 16:9

El juego solo dibuja cada columna nueva del escenario justo antes de que entre en pantalla. Por
eso el port lee el margen derecho del mapa del nivel en la ROM; el izquierdo es lo que el juego
acaba de dibujar. En cada frame comprueba que las dos cosas coinciden. En pantallas fijas, o con el
prototipo (que guarda sus mapas de otra forma), los márgenes quedan en negro.

El 16:9 enseña zonas que el original nunca mostraba, así que alguna vez se ve algo raro: un enemigo
que espera fuera de la pantalla puede verse en un margen antes de actuar, una zona del fondo puede
verse distinta en el borde (el juego la redibuja al avanzar) y donde se acaba el nivel el margen
queda en negro. Con píxeles cuadrados la imagen es más estrecha y los márgenes no llenan una
pantalla 16:9.

> [!WARNING]
> Para que los enemigos se vean venir por los márgenes (A o B), se le dice al juego que los objetos
> hasta 43 píxeles más allá de cada borde son visibles. **Eso cambia un poco la partida**, porque
> algunos enemigos empiezan a actuar algo antes. Con A, además, los enemigos de los márgenes buscan
> el suelo en una zona que el juego no ha dibujado todavía, y algunos (como los Big Man del nivel 2)
> pueden flotar o salirse de su sitio; B lo arregla escribiendo ese suelo desde el mapa del nivel.
> En A y en B la cámara también puede retroceder un poco más que en la placa.
> Si quieres la partida exacta de la placa, elige PLACA o juega en 4:3.

### Sobre el CRT y la curvatura

Con MONITOR CRT o CURVATURA, la imagen la genera el procesador al tamaño de tu pantalla, usando
varios núcleos; cualquier equipo de los últimos años va sobrado. Se ve mejor a pantalla completa o
en ventanas grandes.

<a id="sonido"></a>
## 🔊 Sonido

**SISTEMA > SONIDO:** volumen, silencio, salida y calidad.

| Opción | Valores |
|---|---|
| **SALIDA** | MONO (un altavoz, como la placa), ESTÉREO (por defecto) o ESTÉREO AMPLIO |
| **CALIDAD** | ALTA (por defecto) pasa de los 20,8 kHz de los chips a 48 kHz con un filtro sinc que quita los agudos metálicos; NORMAL es interpolación lineal |

La placa tiene un solo altavoz. En estéreo se reparten sus 12 voces: la música va en las 6 voces FM
(melodía y bajo al centro, el resto a los lados) y los efectos en las voces SSG (las de un chip
algo a la izquierda y las del otro algo a la derecha).

<a id="grabaciones"></a>
## ⏺️ Grabaciones, vídeos y capturas

Una grabación no es un vídeo: guarda **lo que entra en la placa en cada frame**. Como el port hace
exactamente lo mismo que la placa, al volver a meter esas entradas sale la misma partida, píxel a
píxel. Por eso ocupa unos pocos KB por minuto y luego se puede convertir en vídeo.

```mermaid
flowchart LR
    A["Juegas"] -->|F9| B["Grabación .gnginp<br/>(pocos KB)"]
    B -->|F10 o VER| C["Reproductor<br/>rebobinar, saltar, pausa"]
    C -->|F10| D["Tomas el control"]
    B -->|EXPORTAR| E["Vídeo MP4 1080p"]
```

### Grabar y ver

1. **Graba** con F9 (o ESTADOS Y GRABACIONES > GRABAR). Se puede empezar en cualquier momento, y
   los trucos que se usen quedan grabados. F9 otra vez para parar.
2. **Ve la última** con F10, o elige cualquiera en **VER**: ◄ ► recorre las grabaciones, de la más
   nueva a la más vieja, con su versión y duración.
3. **Cuando acaba** (o la paras con F10), sigues jugando tú desde ese punto.

Los ficheros (`.gnginp`) van a la carpeta `grabaciones` y se pueden compartir; `gng fichero.gnginp`
reproduce uno. Reiniciar la placa, cargar un estado o cambiar de versión termina la grabación. Las
partidas vistas desde una grabación no entran en las puntuaciones.

Mientras se graba o se ve, un contador arriba a la derecha muestra el tiempo de juego y el número de
frame (**F**). Es el mismo al grabar y al ver, así que «F 4980» (con P para pausar justo ahí) señala
el momento exacto de un fallo.

> [!NOTE]
> Una grabación solo se reproduce en la versión del port con la que se hizo.

### El reproductor

Mientras se ve una grabación (con el menú cerrado), el port funciona como un reproductor:

| Tecla | Mando | Acción |
|---|---|---|
| ◄ / ► | Cruceta | Velocidad: REW x8, x4, x2, x1, y x0,5, x1, FFWD x1,5, x2, x4, x8 (fuera de x1 no suena) |
| P | X | Pausa; en pausa, ◄ / ► van un frame atrás / adelante |
| ▲ / ▼ | Cruceta | Saltar 10 segundos adelante / atrás |
| G | | Ir a un frame (escribe `4980`) o a un tiempo (`1:23`) y pulsa Intro |
| F10 | | Tomar el control: sigues jugando tú desde ese punto |

La velocidad, o la pausa, sale debajo del contador. Rebobinando se llega como mucho al principio de
la grabación.

### La ficha de cada grabación

Cada grabación guarda una pequeña ficha: la fecha, los filtros que se usaban al empezar (16:9 o
4:3, aspecto, scanlines, CRT, curvatura) y el resumen de la partida (trucos usados, procesador
rápido, nivel máximo alcanzado y puntos). VER muestra parte del resumen junto a la duración:

| Marca | Significa |
|---|---|
| **N3** | Nivel máximo alcanzado (aquí, el 3) |
| **T** | Se usaron trucos |
| **R** | Iba con el procesador rápido |

### Exportar a vídeo

**EXPORTAR** (en ESTADOS Y GRABACIONES) convierte en MP4 la grabación elegida en VER: 1080p a
59,637 imágenes por segundo, con su sonido.

1. Elige la grabación en **VER**.
2. Decide en **CON FILTROS** si el vídeo lleva los filtros que se usaban al grabar o la imagen
   limpia de la placa.
3. Pulsa Intro en **EXPORTAR**. El juego queda en pausa con una barra de progreso (Esc cancela) y,
   al acabar, vuelve donde estabas.

Los vídeos van a la carpeta `videos`, con el resumen de la partida en sus metadatos. También se
puede exportar desde la consola, sin abrir la ventana:

```
gng --exportar fichero.gnginp [salida.mp4] [--sin-filtros]
```

> [!TIP]
> **Con filtros, la exportación es bastante más lenta y el vídeo ocupa más.** Con CRT y curvatura
> puede tardar tanto como la partida, porque cada imagen se calcula a 1080p, y las scanlines son
> mucho detalle fino para el compresor. Como referencia, una partida de 6 minutos ronda los 450 MB
> con filtros y los 230 MB sin ellos.

> [!IMPORTANT]
> Hace falta tener **ffmpeg** instalado. Sin él se guardan las imágenes (PNG) y el sonido (WAV) en
> una carpeta, para montarlos después.

### Capturas de pantalla

**Mayús+F12** guarda un PNG en la carpeta `capturas`, a la resolución de la placa (256×224, o 342×224 en
16:9), sin el menú, el panel ni los filtros. Con el menú abierto, Mayús+F12 captura la pantalla
tal cual, con el menú, para enseñar una opción o mandar un aviso de un fallo.

> [!NOTE]
> F12 sola e Impr Pant también valen, pero a menudo se las queda otro programa: con Recomp Launcher, F12
> es la tecla de captura del propio launcher y no llega al juego.

Todas estas carpetas están junto a la configuración: `~/.config/gng-recomp` (en Windows,
`%APPDATA%\gng-recomp`).

<a id="puntuaciones"></a>
## 🏆 Puntuaciones

El juego original tiene su propia tabla de récords (la BEST RANKING que sale en la demo). Funciona
como en la recreativa: empieza de cero cada vez que arranca la placa, y si entras en ella pones tus
iniciales.

Aparte, el port lleva un **histórico** que no se borra: las 10 mejores de cada versión. No tienes
que hacer nada. Al terminar una partida, si tu puntuación entra en ese top 10 se guarda sola, con
la fase a la que llegaste, la fecha y las iniciales que pusiste en el juego (o las últimas que
usaste, si esta vez no entraste en la tabla del juego).

**Tab > PUNTUACIONES** las enseña versión a versión (izquierda/derecha para cambiar, o TODAS). Si
la partida no fue «limpia», la puntuación lleva marcas, y sale en gris si hubo trucos:

| Marca | Significa |
|---|---|
| **T** | Trucos: modo depuración (vidas infinitas, tiempo parado, modo dios, nivel inicial), cambio de arma o cargar un estado guardado |
| **R** | Se jugó con el procesador RÁPIDO (solo informa: no es un truco) |
| **V** | Se cambió de versión durante la partida, así que la puntuación mezcla dos versiones; se guarda en la que estabas al terminar |

Cada game over se apunta en cuanto sale la pantalla de continuar, así que salir o reiniciar durante
la cuenta atrás no la pierde. No se apunta si reinicias la placa o sales del juego antes.

El histórico está en `puntuaciones.txt`, en la carpeta de la configuración. Cada línea va
**firmada**: si se cambia a mano una puntuación o se añade una inventada, la firma deja de cuadrar y
el juego la ignora (avisa en la terminal). Borrar líneas sí se puede.

> [!NOTE]
> Como el código es público, la firma no es infalible; solo evita que baste con abrir el fichero y
> cambiar un número.

<a id="modo-depuracion"></a>
## 🐞 Modo depuración

Sirve para practicar: vidas infinitas, parar el tiempo, elegir nivel, cambiar de arma y guardar
estados. Está desactivado por defecto, como en la máquina original.

1. Actívalo en **PARTIDA > DEPURACIÓN**. Solo entonces funcionan estas teclas.
2. Al desactivarlo se quitan los trucos que hubiera.

| Tecla | Acción |
|---|---|
| F1 | Panel de depuración |
| L | Vidas infinitas |
| T | Parar el tiempo |
| G | Modo dios: los enemigos y sus disparos no hacen daño (el agua, los fosos y el tiempo sí) |
| W | Cambiar de arma en plena partida |
| + / − (o RePág / AvPág) | Nivel de la siguiente partida (se aplica tras la intro de la princesa) |
| F5 / F7 | Guardar / cargar estado en la ranura elegida (10 por versión) |
| F6 / Mayús+F6 | Ranura siguiente / anterior (también en ESTADOS Y GRABACIONES > RANURA, que dice si está vacía o cuándo se guardó) |

**Con mando:** LB vidas infinitas, RB parar el tiempo, LT modo dios y RT cambiar de arma (los
botones asignados a una acción del juego no cuentan). El menú tiene además una página
**DEPURACIÓN** (Select+Start) con todo esto y el nivel inicial, y la sección de estados de
**ESTADOS Y GRABACIONES**, para hacerlo todo sin teclado.

Esa página trae también **CÁMARA LIBRE**, solo por curiosidad: Arthur puede volver hacia atrás
todo lo que quiera, sin el tope del juego. Así se ven zonas que el juego no espera enseñar, y el
nivel puede romperse (otra paleta, la princesa que desaparece, quedarse atascado). Se guarda en las
grabaciones.

En **DEPURACIÓN > BOTONES DEL MANDO**, cada acción (panel, vidas, tiempo, dios, arma, guardar,
cargar) puede ir en cualquier botón o gatillo libre, también los traseros, o en ninguno: Intro y
después el botón; el mismo otra vez la deja sin ninguno.

> [!NOTE]
> Las puntuaciones de las partidas en las que se usa algo de esto se marcan con **T**.

<a id="pantalla-de-carga-personalizada"></a>
## ⏳ Pantalla de carga personalizada

Mientras la placa arranca, puedes ver de fondo una imagen tuya, con el texto de carga, la versión y
la barra de progreso abajo, sobre una franja oscurecida para que se lean.

1. Pon una imagen PNG en `~/.config/gng-recomp/pantalla_carga.png` (el instalador la copia ahí si
   se lo indicas).
2. Vale cualquier tamaño: se escala para que quepa entera, sin deformarla. Lo ideal es **256×224**
   (la pantalla de la recreativa), o **342×224** si juegas en 16:9, para que ocupe también los
   laterales.
3. Para volver a la pantalla de carga normal, borra el fichero.

---

<div align="center">
<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · **🎮 Manual** · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · [🔌 Hardware](HARDWARE.es.md)</sub>
</div>
