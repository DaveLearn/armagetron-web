// Build configuration for the browser port (upstream generates this with
// autoconf). DEDICATED comes from the build for the server.
#ifndef AA_WEB_CONFIG_H
#define AA_WEB_CONFIG_H

#define VERSION "0.2.9.3.1"
#define PROGTITLE "Armagetron Advanced"
#define PROGNAMEBASE "armagetronad"
#define PROGDIR_SUFFIX ""
#ifdef DEDICATED
#define PROGNAME "armagetronad-dedicated"
#else
#define PROGNAME "armagetronad"
#endif

// Where the page puts the game's files in the virtual filesystem.
#define DATA_DIR "/game"
#define USER_DATA_DIR "/armagetron-user"
#define AA_DATADIR "/game"
#define AA_SYSCONFDIR "/game/config"

#define DONTUSEMEMMANAGER 1
#define HAVE_LIBSDL 1
#define HAVE_LIBXML2 1
#define HAVE_SOCKLEN_T 1
#define HAVE_SELECT 1
#define HAVE_UNISTD_H 1
#define HAVE_ATAN2F 1
#define HAVE_COSF 1
#define HAVE_EXPF 1
#define HAVE_FABSF 1
#define HAVE_FLOORF 1
#define HAVE_LOGF 1
#define HAVE_SINF 1
#define HAVE_SQRTF 1
#define HAVE_TANF 1
#define HAVE_WMEMSET 1
#define HAVE_CLEARENV 1

#endif
