<div align="center">

# 💾 Guía de ROMs

**Las 14 versiones de *Ghosts'n Goblins*: qué necesita cada una y qué cambia**

<sub>[🏠 README](../README.es.md) · [🚀 Instalación](../docs/INSTALL.es.md) · [🎮 Manual](../docs/MANUAL.es.md) · **💾 ROMs** · [🛠️ Desarrollo](../docs/DEVELOPMENT.es.md) · [🔌 Hardware](../docs/HARDWARE.es.md) · [Read in English](README.md)</sub>

</div>

Copia en esta carpeta los zip de las versiones que tengas. `make` compila todas las versiones cuyos
chips encuentre. Si usas el [paquete del motor](../docs/INSTALL.es.md#paquete-del-motor), déjalos en la
carpeta `roms` que está junto al programa; el resto de esta guía vale igual.

> [!IMPORTANT]
> **`gngb.zip` es imprescindible**; las demás versiones son opcionales. Git ignora esta carpeta:
> nada de lo que pongas aquí se sube nunca.

- Da igual cómo se llamen los zip y los ficheros de dentro: **cada chip se reconoce por su CRC**.
- Con el [motor](../docs/INSTALL.es.md#paquete-del-motor) pueden estar en **zip o 7z**. `make` solo lee
  zip.
- Los sets «split» de MAME solo traen los chips que cambian respecto a su padre. Los que faltan se
  toman de los demás sets de la carpeta, así que **deja también los sets padre** (`gng.zip`,
  `gngb.zip`).
- Los sets soportados son los del driver `gng` de MAME 0.289. Las versiones antiguas de MAME a veces
  usaban otros nombres (ver [makaimurbbl](#makaimurbbl)).
- La lista técnica completa (chips, CRC, direcciones del código) está en
  [`tools/versions.py`](../tools/versions.py).

- [📋 Resumen](#resumen)
- [🕹️ Las versiones](#las-versiones)
- [🔍 Diferencias entre revisiones oficiales](#diferencias-entre-revisiones-oficiales)
- [🌏 Diferencias entre regiones](#diferencias-entre-regiones)
- [🥚 Curiosidades comunes](#curiosidades)
- [📖 Fuentes](#fuentes)

<a id="resumen"></a>
## 📋 Resumen

| Set de MAME | Descripción en MAME | Nombre en el menú | Qué cambia respecto a gngb |
|---|---|---|---|
| [gngb](#gngb) | World? set 3 | MUNDIAL 3 | (la base) |
| [gng](#gng) | World? set 1 | MUNDIAL 1 | programa |
| [gnga](#gnga) | World? set 2 | MUNDIAL 2 | solo los gráficos japoneses (crucifijo, letras japonesas) |
| [gngc](#gngc) | World? set 4 | MUNDIAL 4 | programa |
| [gngt](#gngt) | US (licencia de Taito America) | EE.UU. | programa |
| [makaimur](#makaimur) | Makaimura, Japón revisión A? | JAPÓN A | programa, crucifijo, interruptor de invencibilidad |
| [makaimurb](#makaimurb) | Makaimura, Japón revisión B | JAPÓN B | programa, crucifijo, letras japonesas |
| [makaimurc](#makaimurc) | Makaimura, Japón revisión C | JAPÓN C | programa, crucifijo |
| [makaimurg](#makaimurg) | Makaimura, Japón revisión G | JAPÓN G | programa, crucifijo |
| [gngprot](#gngprot) | prototipo | PROTOTIPO | programa, fondos, parte de los sprites, sonido |
| [gngbl](#gngbl) | pirata con crucifijo | PIRATA CRUZ | crucifijo, programa de sonido |
| [gngbla](#gngbla) | pirata | PIRATA (A) | el programa de gng, crucifijo |
| [gngblita](#gngblita) | pirata italiana, más difícil | PIRATA ITALIA | el programa de gng con parches |
| [makaimurbbl](#makaimurbbl) | pirata de la Japón revisión B | PIRATA JAPÓN | el programa de makaimurb |

> [!NOTE]
> **«Crucifijo»:** en las versiones japonesas (y en algunas piratas) el arma número 3 es un
> crucifijo en lugar del escudo de las versiones de exportación.

### Familias de programa

Comparando byte a byte los programas del 6809, las 14 versiones usan **10 programas distintos**:

```mermaid
flowchart LR
    subgraph P1["Programa de gngb"]
        gngb --- gnga --- gngbl
    end
    subgraph P2["Programa de gng"]
        gng --- gngbla
        gng -.->|parche de 30 bytes| gngblita
    end
    subgraph P3["Programa de makaimurb"]
        makaimurb --- makaimurbbl
    end
    subgraph P4["Uno propio cada una"]
        gngc
        gngt
        makaimur
        makaimurc
        makaimurg
        gngprot
    end
```

En el sonido, todas usan el mismo programa salvo gngprot y gngbl, que comparten otro.

### Dificultad

La dificultad de los DIP switches elige un valor de una tabla de 4 bytes que está en el programa y
lo copia a `$57`. Encontrado comparando los programas:

| Versiones | Fácil | Normal | Difícil | Muy difícil |
|---|---|---|---|---|
| Todas las oficiales, gngbl, gngbla, makaimurbbl | 0 | 6 | 24 | 32 |
| gngprot | 4 | 0 | 24 | 32 |
| **gngblita** | **24** | **32** | **48** | **128** |

<a id="las-versiones"></a>
## 🕹️ Las versiones

### gngb

*World? set 3*: **la base del proyecto**. Es el volcado con el que se hizo el port: la versión que se
usa para la verificación contra MAME y con la que se compara cada una de las demás.

### gng

*World? set 1*: el set padre en MAME, con programa propio. El código de MAME lo marca como «rev c?»,
una suposición sobre su revisión.

- Su programa es idéntico, byte a byte, al de la pirata [gngbla](#gngbla).

### gnga

*World? set 2*: el mismo programa que gngb, con los gráficos de la placa japonesa.

- Exactamente el mismo programa del 6809 que gngb; cambian los gráficos: el crucifijo en vez del
  escudo y las letras japonesas (caracteres 512 a 1023, los mismos que [makaimurb](#makaimurb)). La
  pantalla de título se ve igual que la de gngb.
- Según MAME, es una placa más nueva, con cables a la vista y ROMs de máscara cuyas etiquetas ponen
  «CAPSOM» en vez de Capcom. Tiene el crucifijo como sprite del arma, pero conserva el icono del
  escudo en los tiles.
- Sus chips de gráficos son de 32 KB en lugar de 16 KB; en uno de ellos la segunda mitad está vacía
  (todos los bytes a FF).
- Es el hallazgo más reciente: según TCRF se descubrió y se añadió a MAME en febrero de 2026, lo que
  obligó a MAME a renumerar los sets mundiales (este pasó a ser el Mundial 2).

### gngc

*World? set 4*: programa propio. Según TCRF es probablemente la última revisión y, sin embargo, en
varios detalles (unicornios, esqueleto y vida de los jefes del nivel 6) coincide con las japonesas y
no con las otras mundiales. Ver la
[comparación de revisiones oficiales](#diferencias-entre-revisiones-oficiales).

### gngt

*Versión de EE.UU., con licencia de Taito America*: programa propio. MAME indica sus placas como
85606-A-4 (CPU y sonido) y 85606-B-3 (vídeo).

- Su pantalla de título cambia el aviso de copyright (ver
  [diferencias entre regiones](#diferencias-entre-regiones)).

### makaimur

*Makaimura, Japón revisión A?*: programa propio, con crucifijo.

- Es la única versión con un **interruptor de invencibilidad de fábrica** (bit 7 del DSW2, sin uso
  en las demás): el juego lo consulta en sus rutinas de colisión. El port lo muestra como
  PARTIDA > INVENCIBLE solo con esta versión.
- Según TCRF, su test de sonido tiene dos fallos (cada pista suena una sola vez por pulsación, y la
  música no se para nunca una vez empezada), y no comprueba la ROM ni la RAM al arrancar. Ver la
  [comparación de revisiones oficiales](#diferencias-entre-revisiones-oficiales).

### makaimurb

*Makaimura, Japón revisión B*: programa propio, con crucifijo y las letras japonesas (cambian los
caracteres 512 a 1023). MAME identifica sus placas como 85606-A-3 / 85606-B-3.

### makaimurc

*Makaimura, Japón revisión C*: programa propio, con crucifijo. Ver la
[comparación de revisiones oficiales](#diferencias-entre-revisiones-oficiales).

### makaimurg

*Makaimura, Japón revisión G*: programa propio, con crucifijo. Ver la
[comparación de revisiones oficiales](#diferencias-entre-revisiones-oficiales).

### gngprot

*Prototipo*: incompleto de origen; programa, fondos, parte de los sprites y programa de sonido
propios.

- Es la única versión que no copia a la RAM su rutina de comprobación de la ROM.
- Guarda el mapa de los niveles de otra forma, así que en 16:9 sus márgenes quedan en negro.
- Su tabla de récords está en `$1508` en vez de en `$1518`.
- Su tabla de dificultad es 4 / 0 / 24 / 32: en esta placa «normal» es en realidad más fácil que
  «fácil».
- Comparte el programa de sonido con [gngbl](#gngbl).
- Según TCRF, tras cada jefe suena una música corta que el juego final no usa nunca (la pista 39).

### gngbl

*Pirata con crucifijo*: el programa de gngb con los sprites del crucifijo de las versiones japonesas
y el programa de sonido del prototipo.

### gngbla

*Pirata*: copia exacta del programa de [gng](#gng), con crucifijo.

> [!IMPORTANT]
> Su zip no trae el chip de las direcciones 4000-7FFF: es el de gng (`mm_c_04`, CRC 4f94130f), así
> que **necesita también `gng.zip`**.

- Se añadió a MAME en la versión 0.276.

### gngblita

*Pirata italiana, más difícil*: el programa de gng con 30 bytes cambiados:

1. **Dificultad:** la tabla pasa a 24 / 32 / 48 / 128, así que su «normal» es el «muy difícil»
   original, y su «muy difícil» va mucho más allá de cualquier versión oficial.
2. **Tiempo:** una rutina nueva comprueba si el tiempo ya está a 0 antes de restar; si es así, va
   directa a «se acabó el tiempo». Sin esa comprobación el contador podría dar la vuelta de 0 a
   65535 segundos.
3. **Sin test de ROM:** la llamada a la rutina de comprobación se cambia por NOP.
4. Cambia un byte en 4000 (CC → 04); no se sabe para qué.

### makaimurbbl

*Pirata de la Japón revisión B*: copia exacta del programa de [makaimurb](#makaimurb), en chips de
otro tamaño y otra disposición.

- Según MAME, sus sprites son los de gng, así que tiene el **escudo** en vez del crucifijo, y su zip
  no trae los chips de sprites ni de letras (se toman del set padre).

> [!TIP]
> En MAME 0.272 y 0.273 este set se llamaba **makaimurba** («Japan revision B, alt GFX»); las
> versiones posteriores lo renombraron makaimurbbl. Si buscas makaimurba, es esta.

<a id="diferencias-entre-revisiones-oficiales"></a>
## 🔍 Diferencias entre revisiones oficiales

[The Cutting Room Floor](https://tcrf.net/Ghosts%27n_Goblins_(Arcade)) (TCRF) compara las ocho
revisiones oficiales con los nombres actuales de MAME. En febrero de 2026 apareció un set mundial que
no se conocía y MAME renumeró los sets mundiales (el nuevo pasó a ser el Mundial 2), así que las
fuentes antiguas usan otros números.

El orden de salida probable, según TCRF:

```mermaid
flowchart LR
    A["Japón A"] --> C["Japón C"] --> W1["Mundial 1"] --> US["EE.UU."] --> W2["Mundial 2"]
    W2 --> G["Japón G"] --> W3["Mundial 3"] --> W4["Mundial 4"]
```

| | Japón A<br>makaimur | Japón C<br>makaimurc | Japón G<br>makaimurg | EE.UU.<br>gngt | Mundial 1<br>gng | Mundial 2<br>gnga | Mundial 3<br>gngb | Mundial 4<br>gngc |
|---|---|---|---|---|---|---|---|---|
| Interruptor de invencibilidad | sí | no | no | no | no | no | no | no |
| Comprobación de ROM/RAM al arrancar | no | sí | sí | sí | sí | sí | sí | sí |
| Fallos del test de sonido | sí | no | no | no | no | no | no | no |
| Fallo del jefe fuera de pantalla | sí | sí | no | sí | no | no | no | sí |
| Cuelgue de la demo | ? | ? | no | ? | ? | sí | sí | ? |
| Fallo de la alarma de tiempo | no | no | no | no | sí | sí | sí | sí |
| Unicornios al principio del nivel 6 | 1 | 2 | 1 | 2 | 2 | 2 | 2 | 1 |
| Último esqueleto del nivel 6 | lejos | lejos | lejos | cerca | cerca | cerca | cerca | lejos |
| Vida de cada jefe del nivel 6 | 4 | 4 | 4 | 8 | 8 | 8 | 8 | 4 |

| Fallo | En qué consiste |
|---|---|
| **Test de sonido** | En la Japón A cada pista solo suena una vez por pulsación, y la música no se para nunca una vez empezada |
| **Jefe fuera de pantalla** | Si un jefe sale de la pantalla con el scroll, desaparece y el juego actúa como si lo hubieras vencido (es más fácil en los niveles 4 y 5) |
| **Cuelgue de la demo** | La demo es pseudoaleatoria; si se deja funcionando muchas horas, acaba colgándose en la puerta del nivel 1 (visto al menos en los Mundial 2 y 3) |
| **Alarma de tiempo** | Cuando empieza a sonar ya no se para, aunque el tiempo se reinicie en otra parte del nivel |
| **Esqueleto del nivel 6** | Si está pegado a la escalera, hay que subir para despertarlo y volver a bajar para que no te dé |

> [!NOTE]
> Son hallazgos de TCRF; no se han comprobado uno a uno en el port. Las piratas [gngbla](#gngbla) y
> [gngbl](#gngbl) tienen exactamente el mismo programa que la Mundial 1 y la Mundial 3,
> respectivamente.

<a id="diferencias-entre-regiones"></a>
## 🌏 Diferencias entre regiones

También según TCRF:

- **Crucifijo:** el crucifijo japonés y el escudo de exportación son solo un cambio de aspecto; las
  dos armas se comportan igual.
- **Nivel 6:** la última subida antes de los dos jefes finales es más difícil en las revisiones
  japonesas: hay un Red Arremer más (uno de ellos invisible hasta que te acercas), y cada hueco con
  un ogro en las versiones de exportación tiene dos.
- **Pantalla de título de EE.UU.:** la versión de Taito cambia el aviso de copyright: el año en
  números arábigos en vez de romanos, Taito America en vez de Capcom, y una línea de «licencia de
  Capcom».

<a id="curiosidades"></a>
## 🥚 Curiosidades comunes a todas las versiones

Según TCRF:

- El programa de sonido guarda un mensaje oculto de su programador, **Toshio Arima**, a partir de la
  dirección 003E de la CPU de sonido.
- Los gráficos incluyen un diseño alternativo sin usar del indicador TIME, un cursor (seguramente
  para la pantalla de iniciales) y los signos «!?» y «!!», que no se usan.
- Una música corta (la pista 39) no se usa en el juego final; sonaba al vencer a un jefe en el
  prototipo.

<a id="fuentes"></a>
## 📖 Fuentes

| Fuente | Qué aporta |
|---|---|
| MAME, driver `gng`: [`src/mame/capcom/gng.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/capcom/gng.cpp) | Lista de sets, notas de las placas, interruptor de invencibilidad, contenido de las ROMs |
| Arcade Database (arcadeitalia): [makaimurba](https://adb.arcadeitalia.net/dettaglio_mame.php?game_name=makaimurba), [gngbla](https://adb.arcadeitalia.net/dettaglio_mame.php?game_name=gngbla) | El cambio de nombre a makaimurbbl y la primera versión de MAME con gngbla |
| The Cutting Room Floor: [Ghosts'n Goblins (Arcade)](https://tcrf.net/Ghosts%27n_Goblins_(Arcade)) | Diferencias entre revisiones y regiones, contenido sin usar, mensaje oculto (citando a su vez a Insert Coyne y su propia investigación) |
| Este proyecto ([`tools/versions.py`](../tools/versions.py)) | Las familias de programa, las tablas de dificultad, el parche de gngblita y los chips de 32 KB de gnga, sacados de comparar las ROMs byte a byte al añadir cada versión |

---

<div align="center">
<sub>[🏠 README](../README.es.md) · [🚀 Instalación](../docs/INSTALL.es.md) · [🎮 Manual](../docs/MANUAL.es.md) · **💾 ROMs** · [🛠️ Desarrollo](../docs/DEVELOPMENT.es.md) · [🔌 Hardware](../docs/HARDWARE.es.md)</sub>
</div>
