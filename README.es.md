# gng-recomp

**[Read in English](README.md)**

**Versión nativa para Linux (y Windows) del arcade *Ghosts'n Goblins* (Capcom,
1985), hecha recompilando estáticamente a C el programa 6809 original.**

No es un emulador: el código de la placa original se ha traducido, instrucción
a instrucción, a C y se compila como un programa normal de Linux. Se juega
exactamente igual que la recreativa (su memoria se compara byte a byte con
MAME) y añade algunos extras modernos.

> **Proyecto no oficial.** No tiene relación con Capcom ni cuenta con su
> aprobación. **Este repositorio no incluye el juego:** necesitas tus propias
> ROMs (el contenido de los chips de la placa original). Sin ellas no funciona.

---

## Contenido

- [Qué es](#qué-es)
- [Filosofía](#filosofía)
- [Cómo funciona](#cómo-funciona)
- [Qué necesitas](#qué-necesitas)
- [Extras](#extras)
- [Documentación](#documentación)
- [Licencia y derechos de autor](#licencia-y-derechos-de-autor)

## Qué es

*Ghosts'n Goblins* (*Makaimura* en Japón) es la recreativa de Capcom de 1985 en
la que Sir Arthur se abre paso por cementerios, bosques y castillos para
rescatar a la princesa, y pierde la armadura al primer golpe.

gng-recomp ejecuta ese programa original de forma nativa en Linux:

- **El juego de verdad:** el mismo código, los mismos tiempos, las mismas
  ralentizaciones y los mismos fallos. El port se ha comparado con MAME byte a
  byte, frame a frame.
- **Las 14 versiones conocidas** del juego en un solo ejecutable (mundiales,
  americana, japonesas, prototipo y piratas), que se eligen en un menú.
- **Comodidades modernas:** modo 16:9 que enseña más de cada nivel, sonido
  estéreo, efectos de monitor CRT, mandos, controles configurables, un
  histórico de puntuaciones y menú en castellano, inglés y ruso.

## Filosofía

1. **Lo primero, la fidelidad.** La lógica del juego es el programa 6809
   original, no una reimplementación. No se «mejora» nada de la jugabilidad: si
   la recreativa lo hacía, el port también. Cada cambio se comprueba contra MAME.
2. **Los extras son opcionales y van fuera del juego.** El 16:9, el estéreo, los
   efectos CRT o el histórico de puntuaciones se añaden *alrededor* del código
   original. Con la configuración de serie tienes la recreativa tal cual.
3. **Nada del juego en el repositorio.** Solo se publican las herramientas y el
   código propio del port. Cada usuario compila el juego con sus ROMs; no se
   distribuyen programas ya compilados, porque llevarían dentro el juego.
4. **Fácil para cualquiera.** Cuatro paquetes, unos pocos comandos que se copian
   y se pegan, y un instalador que pone el juego en el menú de aplicaciones.

## Cómo funciona

```
 tus ROMs (gngb.zip ...)
        │
        ▼
 tools/build_versions.py ── reconoce cada chip por su CRC
        │
        ├─► tools/recomp.py ── traduce cada instrucción del 6809 a C
        │                       (toda la ROM, con los ciclos exactos)
        ├─► extrae gráficos, programa de sonido y datos de los niveles
        ▼
 gcc  ──► build/gng  (el juego como programa nativo, con todas las versiones)
```

- **CPU principal (Motorola 6809):** recompilada estáticamente a C. Se traduce
  cualquier instrucción posible de la ROM, con los flags y los ciclos exactos,
  así que los tiempos coinciden con los de la placa. También se trata el trocito
  de código que el juego copia a la RAM y ejecuta desde allí.
- **Placa de sonido (Zilog Z80 + 2 × Yamaha YM2203):** emulada, con un
  sintetizador FM/SSG escrito desde cero y calibrado contra MAME.
- **Vídeo:** una reimplementación del hardware de tiles y sprites de la placa,
  comprobada píxel a píxel con capturas de MAME.
- **Verificación:** una versión sin ventana juega una partida grabada y vuelca
  la RAM en cada frame; los volcados tienen que ser idénticos a los de MAME.

Los detalles, en la [documentación de desarrollo](docs/DEVELOPMENT.es.md).

## Qué necesitas

- Un PC con **Linux** (probado en Arch/EndeavourOS, Debian, Ubuntu y Fedora) o
  **Windows** (se compila con MSYS2). En **macOS** también debería funcionar
  (sin probar todavía).
- Las **ROMs del juego en formato MAME**: como mínimo **`gngb.zip`**. Las demás
  versiones son opcionales; ver la [guía de ROMs](roms/README.es.md).
- Para compilar: un compilador de C, `make`, Python 3 con NumPy y Pillow, y SDL2.
  Un solo comando por distribución, en la [guía de instalación](docs/INSTALL.es.md).

Compilarlo todo lleva entre medio minuto y unos minutos. Una vez compilado,
`./instalar.sh` lo instala en el menú de aplicaciones, y ya no hacen falta ni
las ROMs ni la carpeta del proyecto.

## Extras

| Extra | Qué hace |
|---|---|
| **14 versiones** | Mundiales 1 a 4, americana (Taito), japonesas A, B, C y G, el prototipo y cuatro piratas |
| **Cambio de versión en plena partida** | Cambias de versión durante la partida: el cambio se hace al morir o al acabar el nivel, y sigues en el mismo sitio con tus vidas y tu puntuación |
| **Modo 16:9** | 43 píxeles más de escenario a cada lado, leídos del mapa del nivel en la ROM; los enemigos se ven venir por los márgenes |
| **Sonido estéreo** | Las 12 voces de la placa repartidas en estéreo (el original es mono), con remuestreo de alta calidad |
| **Efectos CRT** | Scanlines, monitor CRT (máscara de ranura, resplandor, haz que engorda con el brillo) y curvatura de la pantalla, combinables |
| **Controles** | Teclado y hasta dos mandos, configurables para los dos jugadores |
| **Histórico de puntuaciones** | Las 10 mejores de cada versión, guardadas solas con las iniciales que pones en el juego, y marcadas si hubo trucos |
| **Modo depuración** | Vidas infinitas, tiempo parado, modo dios, selector de nivel, cambio de arma y estados guardados, para practicar |
| **Pantalla de carga** | Mientras la placa hace su test de memoria, con una imagen tuya de fondo si quieres |
| **Instalador** | Pone el juego en el menú de aplicaciones (Linux) o en el menú Inicio (Windows), con su propio icono |
| **Idiomas** | Menús en castellano, inglés y ruso; se pueden añadir más con un fichero de texto |

## Documentación

| Documento | Contenido |
|---|---|
| [Guía de instalación](docs/INSTALL.es.md) | Dependencias, ROMs, compilación, instalación y problemas habituales |
| [Manual de uso](docs/MANUAL.es.md) | Controles, menú, modos de vídeo, puntuaciones, modo depuración |
| [Guía de ROMs](roms/README.es.md) | Las 14 versiones: qué cambia en cada una y curiosidades encontradas por el camino |
| [Desarrollo](docs/DEVELOPMENT.es.md) | Cómo está hecho: recompilador, verificación contra MAME, herramientas, organización del código |
| [Notas del hardware](docs/HARDWARE.es.md) | La placa, mapas de memoria, variables de RAM, DIP switches, formato del mapa de los niveles |

## Licencia y derechos de autor

El **código de este proyecto** es software libre, publicado bajo la **Licencia
Pública General de GNU, versión 3 o posterior**. Ver [`LICENSE`](LICENSE).

*Ghosts'n Goblins* y *Makaimura* son marcas de **Capcom**. El programa del
juego, sus gráficos, su música y su sonido pertenecen a sus dueños, **no forman
parte de este repositorio** y no están cubiertos por su licencia. Para jugar
tienes que aportar tus propias ROMs. Lo que compiles con ellas lleva dentro el
propio juego: es para tu uso personal y no se puede compartir.

Este proyecto se apoya en el trabajo de los desarrolladores de
[MAME](https://www.mamedev.org/), cuyo driver `gng` es la referencia del
hardware y de la lista de versiones, y cuyo emulador se ha usado para
verificar el port.
