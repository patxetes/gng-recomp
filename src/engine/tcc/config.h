/* Settings for building TinyCC as a library inside the engine. It replaces the
   config.h that TinyCC's own 'configure' writes, so the same file works on every
   system and when cross-compiling. */
#define TCC_VERSION "0.9.28rc"

#if defined(__x86_64__) || defined(_M_X64)
# define TCC_TARGET_X86_64 1
#elif defined(__aarch64__) || defined(_M_ARM64)
# define TCC_TARGET_ARM64 1
#else
# error "The engine only supports x86-64 and arm64"
#endif

#ifdef _WIN32
# define TCC_TARGET_PE 1
#elif defined(__APPLE__)
# define TCC_TARGET_MACHO 1
# define CONFIG_NEW_MACHO 1
#endif

/* The engine never looks for headers or libraries on the player's computer */
#define CONFIG_TCCDIR ""
#define CONFIG_TCC_PREDEFS 1
#define CONFIG_TCC_BACKTRACE 0
#define CONFIG_TCC_BCHECK 0
