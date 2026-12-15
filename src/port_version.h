#ifndef GNG_PORT_VERSION_H
#define GNG_PORT_VERSION_H

/* Versión del port y novedades de esta entrega (se ven al arrancar) */
#define PORT_VERSION "2026.12.15-1"
#define PORT_NOTES \
    "El stick izquierdo también mueve el menú (con repetición al mantenerlo)\n" \
    "ESTADOS Y GRABACIONES vuelve a tener CARGAR (F7)\n" \
    "F12 con el menú abierto captura la pantalla tal cual, con el menú\n" \
    "CONTROLES: flechas de verdad para cursor izquierda y derecha\n" \
    "Ayuda de MODO DEPURACIÓN al día (trucos, nivel y botones del mando)\n" \
    "Modo portable: con portable.txt junto al ejecutable, todo se guarda ahí\n" \
    "gng --grabar: graba desde el encendido de la placa, para la prueba larga\n" \
    "  contra MAME (gng_headless --prueba-larga, mame/prueba_larga.lua)\n" \
    "Textos en inglés del menú y documentación repasados\n" \
    "EXPORTAR ya no muestra < > (solo Intro)\n" \
    "Vídeos exportados un tercio más pequeños (H.264 CRF 22 en vez de 18)\n" \
    "Exportar a vídeo: EXPORTAR (ESTADOS Y GRABACIONES) pasa a MP4 1080p con\n" \
    "  sonido la grabación elegida en VER, con barra de progreso (Esc cancela);\n" \
    "  CON FILTROS: los de la grabación o la imagen limpia. Carpeta videos.\n" \
    "  Necesita ffmpeg (sin él, PNG + WAV). gng --exportar FICHERO [salida]\n" \
    "Las grabaciones guardan una ficha: fecha, filtros al empezar y resumen\n" \
    "  (trucos, procesador rápido, nivel máximo, puntos); VER muestra N, T, R\n" \
    "Reproductor de grabaciones: < > velocidad (REW x8 a x8), P pausa y\n" \
    "  fotograma a fotograma, arriba/abajo 10 s, G ir a un frame o tiempo;\n" \
    "  F10 toma el control. FFWD al avanzar rápido; al rebobinar, los márgenes\n" \
    "  del 16:9 ya no salen mal; rebobinar al final ya no acaba la reproducción\n" \
    "GUARDAR (estados) solo con Intro; en castellano, siempre «INTRO»\n" \
    "Menú ESTADOS Y GRABACIONES: ranura de estado (Intro la carga) y guardar;\n" \
    "  grabar, ver cualquier grabación con < > y cuántas hay (sustituye a\n" \
    "  GRABAR y VER de SISTEMA y a GUARDAR y CARGAR de DEPURACIÓN)\n" \
    "Estados guardados: 10 ranuras por versión; F6 / Mayús+F6 cambian de\n" \
    "  ranura (F5 guarda y F7 carga en la elegida)\n" \
    "Capturas de pantalla: F12 (PNG a la resolución de la placa, en la\n" \
    "  carpeta capturas de la configuración)\n" \
    "Grabación de partidas: F9 graba, F10 ve la última (también en SISTEMA);\n" \
    "  ficheros .gnginp de pocos KB que reproducen la partida exacta; un\n" \
    "  contador (tiempo y frame) dice en qué momento pasa cada cosa\n" \
    "SISTEMA > INICIO RÁPIDO: EMPEZAR (o A en la demo) mete la moneda si no\n" \
    "  hay créditos (desactivado de serie, como la placa)\n" \
    "DEPURACIÓN > BOTONES DEL MANDO: cada truco en el botón o gatillo que\n" \
    "  quieras, o en ninguno (guardar y cargar con un solo botón)"

#endif
