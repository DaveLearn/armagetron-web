// The part of the SDL 1.2 API that Armagetron Advanced uses, implemented
// directly on browser APIs in ../sdl_web.cpp. Constants match SDL 1.2: key
// numbers are stored in the game's configuration files.
#ifndef AA_WEB_SDL_H
#define AA_WEB_SDL_H
#include <stdint.h>
#include <stdio.h>

typedef uint8_t Uint8;  typedef int8_t Sint8;
typedef uint16_t Uint16; typedef int16_t Sint16;
typedef uint32_t Uint32; typedef int32_t Sint32;
#define SDLCALL

struct SDL_version { Uint8 major, minor, patch; };
#define SDL_VERSION_ATLEAST(X, Y, Z) ((X) * 1000 + (Y) * 100 + (Z) <= 1215)
const SDL_version * SDL_Linked_Version();

#define SDL_INIT_AUDIO 0x00000010
#define SDL_INIT_VIDEO 0x00000020
int SDL_Init( Uint32 flags );
int SDL_InitSubSystem( Uint32 flags );
void SDL_QuitSubSystem( Uint32 flags );
Uint32 SDL_WasInit( Uint32 flags );
void SDL_Quit();
const char * SDL_GetError();
void SDL_ClearError();
void SDL_Delay( Uint32 ms );

// ---- Video
#define SDL_SWSURFACE  0x00000000
#define SDL_OPENGL     0x00000002
#define SDL_DOUBLEBUF  0x40000000
#define SDL_FULLSCREEN (int)0x80000000
struct SDL_Rect { Sint16 x, y; Uint16 w, h; };
struct SDL_PixelFormat
{
    void * palette;
    Uint8 BitsPerPixel, BytesPerPixel;
    Uint32 Rmask, Gmask, Bmask, Amask;
};
struct SDL_Surface
{
    Uint32 flags;
    SDL_PixelFormat * format;
    int w, h;
    Uint16 pitch;
    void * pixels;
};
struct SDL_VideoInfo { SDL_PixelFormat * vfmt; int current_w, current_h; };
enum SDL_GLattr
{
    SDL_GL_RED_SIZE, SDL_GL_GREEN_SIZE, SDL_GL_BLUE_SIZE, SDL_GL_ALPHA_SIZE, SDL_GL_BUFFER_SIZE,
    SDL_GL_DOUBLEBUFFER, SDL_GL_DEPTH_SIZE, SDL_GL_SWAP_CONTROL = 16
};
const SDL_VideoInfo * SDL_GetVideoInfo();
SDL_Rect ** SDL_ListModes( SDL_PixelFormat *, Uint32 flags );
int SDL_VideoModeOK( int w, int h, int bpp, Uint32 flags );
SDL_Surface * SDL_SetVideoMode( int w, int h, int bpp, Uint32 flags );
int SDL_GL_SetAttribute( SDL_GLattr, int );
int SDL_GL_GetAttribute( SDL_GLattr, int * );
void SDL_GL_SwapBuffers();
void SDL_WM_SetCaption( const char * title, const char * icon );
void SDL_WM_SetIcon( SDL_Surface *, Uint8 * );
int SDL_WM_IconifyWindow();
int SDL_ShowCursor( int );
void SDL_WarpMouse( Uint16 x, Uint16 y );
SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int w, int h, int bpp, Uint32 r, Uint32 g, Uint32 b, Uint32 a );
SDL_Surface * SDL_ConvertSurface( SDL_Surface *, SDL_PixelFormat *, Uint32 flags );
void SDL_FreeSurface( SDL_Surface * );
int SDL_SaveBMP( SDL_Surface *, const char * file );

// ---- Events
#define SDL_APPMOUSEFOCUS 0x01
#define SDL_APPINPUTFOCUS 0x02
#define SDL_APPACTIVE     0x04
enum
{
    SDL_NOEVENT = 0, SDL_ACTIVEEVENT = 1, SDL_KEYDOWN, SDL_KEYUP, SDL_MOUSEMOTION,
    SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_QUIT = 12
};
#define SDL_RELEASED 0
#define SDL_PRESSED 1

enum SDLKey
{
    SDLK_UNKNOWN = 0, SDLK_BACKSPACE = 8, SDLK_TAB = 9, SDLK_RETURN = 13, SDLK_PAUSE = 19, SDLK_ESCAPE = 27,
    SDLK_SPACE = 32,
    SDLK_0 = 48, SDLK_9 = 57,
    SDLK_a = 97, SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i, SDLK_j, SDLK_k, SDLK_l, SDLK_m,
    SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s, SDLK_t, SDLK_u, SDLK_v, SDLK_w, SDLK_x, SDLK_y, SDLK_z,
    SDLK_DELETE = 127,
    SDLK_KP0 = 256, SDLK_KP_PERIOD = 266, SDLK_KP_DIVIDE, SDLK_KP_MULTIPLY, SDLK_KP_MINUS, SDLK_KP_PLUS, SDLK_KP_ENTER, SDLK_KP_EQUALS,
    SDLK_UP = 273, SDLK_DOWN, SDLK_RIGHT, SDLK_LEFT, SDLK_INSERT, SDLK_HOME, SDLK_END, SDLK_PAGEUP, SDLK_PAGEDOWN,
    SDLK_F1 = 282, SDLK_F15 = 296,
    SDLK_NUMLOCK = 300, SDLK_CAPSLOCK, SDLK_SCROLLOCK, SDLK_RSHIFT, SDLK_LSHIFT, SDLK_RCTRL, SDLK_LCTRL,
    SDLK_RALT, SDLK_LALT, SDLK_RMETA, SDLK_LMETA, SDLK_LSUPER, SDLK_RSUPER, SDLK_MODE, SDLK_COMPOSE,
    SDLK_HELP, SDLK_PRINT, SDLK_SYSREQ, SDLK_BREAK, SDLK_MENU, SDLK_POWER, SDLK_EURO, SDLK_UNDO, SDLK_LAST
};
enum SDLMod
{
    KMOD_NONE = 0, KMOD_LSHIFT = 1, KMOD_RSHIFT = 2, KMOD_LCTRL = 0x40, KMOD_RCTRL = 0x80,
    KMOD_LALT = 0x100, KMOD_RALT = 0x200, KMOD_LMETA = 0x400, KMOD_RMETA = 0x800
};
#define KMOD_CTRL  (KMOD_LCTRL | KMOD_RCTRL)
#define KMOD_SHIFT (KMOD_LSHIFT | KMOD_RSHIFT)
#define KMOD_ALT   (KMOD_LALT | KMOD_RALT)
#define KMOD_META  (KMOD_LMETA | KMOD_RMETA)

struct SDL_keysym { Uint8 scancode; SDLKey sym; SDLMod mod; Uint16 unicode; };
struct SDL_ActiveEvent { Uint8 type, gain, state; };
struct SDL_KeyboardEvent { Uint8 type, which, state; SDL_keysym keysym; };
struct SDL_MouseMotionEvent { Uint8 type, which, state; Uint16 x, y; Sint16 xrel, yrel; };
struct SDL_MouseButtonEvent { Uint8 type, which, button, state; Uint16 x, y; };
union SDL_Event
{
    Uint8 type;
    SDL_ActiveEvent active;
    SDL_KeyboardEvent key;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
};
typedef int ( *SDL_EventFilter )( const SDL_Event * );
void SDL_SetEventFilter( SDL_EventFilter );
void SDL_PumpEvents();
int SDL_PollEvent( SDL_Event * );
int SDL_EnableUNICODE( int );
const char * SDL_GetKeyName( SDLKey );
Uint8 SDL_GetAppState();

// ---- Sound
#define AUDIO_U8     0x0008
#define AUDIO_S16LSB 0x8010
#define AUDIO_S16SYS AUDIO_S16LSB
struct SDL_AudioSpec
{
    int freq;
    Uint16 format;
    Uint8 channels, silence;
    Uint16 samples;
    Uint32 size;
    void ( *callback )( void * userdata, Uint8 * stream, int len );
    void * userdata;
};
struct SDL_AudioCVT { int needed; Uint8 * buf; int len, len_cvt, len_mult; double len_ratio; };
struct SDL_RWops { FILE * f; };
SDL_RWops * SDL_RWFromFile( const char * file, const char * mode );
SDL_AudioSpec * SDL_LoadWAV_RW( SDL_RWops *, int freesrc, SDL_AudioSpec *, Uint8 ** buf, Uint32 * len );
void SDL_FreeWAV( Uint8 * );
int SDL_OpenAudio( SDL_AudioSpec * desired, SDL_AudioSpec * obtained );
void SDL_CloseAudio();
void SDL_PauseAudio( int );
void SDL_LockAudio();
void SDL_UnlockAudio();
int SDL_BuildAudioCVT( SDL_AudioCVT *, Uint16, Uint8, int, Uint16, Uint8, int );
int SDL_ConvertAudio( SDL_AudioCVT * );

// ---- Threads: there are none here, so locks do nothing.
struct SDL_mutex;
struct SDL_Thread;
static inline SDL_mutex * SDL_CreateMutex() { return 0; }
static inline void SDL_DestroyMutex( SDL_mutex * ) {}
static inline int SDL_mutexP( SDL_mutex * ) { return 0; }
static inline int SDL_mutexV( SDL_mutex * ) { return 0; }
static inline SDL_Thread * SDL_CreateThread( int ( * )( void * ), void * ) { return 0; }
static inline void SDL_WaitThread( SDL_Thread *, int * ) {}
#endif
