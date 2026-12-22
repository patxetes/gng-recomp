#ifndef GNG_PLATFORM_H
#define GNG_PLATFORM_H

/* Lo poco que cambia entre Linux y Windows: carpetas, ficheros y hilos.
   No depende de SDL, para que también lo use build/gng_headless. */

#ifdef _WIN32
#define PLAT_SEP '\\'
#else
#define PLAT_SEP '/'
#endif

/* Carpeta del ejecutable (sin barra final), o "" si no se sabe */
const char *plat_exe_dir(void);
int plat_portable(void);              /* 1 si hay portable.txt junto al ejecutable */
/* Folder given by Recomp Launcher for everything the game writes ($RECOMPLAUNCHER_DATA),
   or NULL when it was not started from there. It wins over portable.txt */
const char *plat_launcher_data(void);
/* Carpeta personal de configuración del port, sin crearla (con el launcher, la suya):
   Linux $XDG_CONFIG_HOME/gng-recomp o ~/.config/gng-recomp;
   Windows %APPDATA%\gng-recomp */
const char *plat_config_dir(void);
/* Carpeta de datos instalados del usuario (puede no existir; con el launcher, la suya):
   Linux $XDG_DATA_HOME/gng-recomp o ~/.local/share/gng-recomp;
   Windows %LOCALAPPDATA%\gng-recomp */
const char *plat_user_data_dir(void);
/* Create a folder, and the ones above it if needed */
void plat_mkdir(const char *dir);
int plat_file_exists(const char *path);
int plat_is_dir(const char *path);
/* Sustituir 'to' por 'from' (en Windows rename no pisa ficheros) */
int plat_rename(const char *from, const char *to);
/* Llamar a fn(nombre, ctx) por cada fichero de la carpeta (sin . ni ..) */
void plat_list_dir(const char *dir, void (*fn)(const char *name, void *ctx), void *ctx);
/* Language of the system as two letters ("es"), or "" where the environment variables say it (all but Windows) */
const char *plat_language(void);
/* Núcleos del procesador */
int plat_cpu_count(void);

/* Hilos */
typedef struct plat_thread plat_thread;
plat_thread *plat_thread_start(void (*fn)(void *), void *arg);   /* NULL si falla */
void plat_thread_join(plat_thread *t);

#endif
