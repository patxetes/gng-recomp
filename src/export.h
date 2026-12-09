#ifndef GNG_EXPORT_H
#define GNG_EXPORT_H

/* Exportar una grabación a vídeo: se reproduce sin ventana, a toda velocidad,
   y las imágenes y el sonido van a ffmpeg (programa externo), que hace un MP4
   (H.264 + AAC) a 1080 líneas. Sin ffmpeg, una carpeta de PNG y un WAV.
   No depende de SDL. La versión del juego de la grabación tiene que estar ya
   cargada (rec_peek_version). Deja la placa al final de la grabación. */

typedef struct {
    int wide, wide_original;    /* 16:9; márgenes como la placa */
    int aspect43;               /* 4:3 de monitor arcade (0: píxel cuadrado) */
    int scanlines, crt, curve;  /* filtros, como en cfg */
} export_look_t;

/* look: el aspecto si la grabación no tiene ficha (o se quieren otros).
   filters: 0 = imagen limpia de la placa. out: el .mp4 (sin ffmpeg, la carpeta
   se llama igual sin la extensión). Devuelve 0 si ha empezado. */
int  export_start(const char *rec, const char *out, int filters, const export_look_t *look);
int  export_step(void);         /* un trozo; 1 = sigue, 0 = terminado, -1 = error */
int  export_progress(void);     /* 0-1000 */
void export_cancel(void);
int  export_busy(void);
int  export_used_ffmpeg(void);  /* 0: salieron PNG + WAV */
const char *export_output(void);    /* el fichero o la carpeta que ha salido */
const char *export_error(void);
int  export_have_ffmpeg(void);

#endif
