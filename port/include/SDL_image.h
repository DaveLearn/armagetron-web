#ifndef AA_WEB_SDL_IMAGE_H
#define AA_WEB_SDL_IMAGE_H
#include "SDL.h"
SDL_Surface * IMG_Load( const char * file );   // PNG and JPEG
static inline int IMG_InvertAlpha( int ) { return 0; }
#endif
