// The parts of SDL 1.2 the game uses, on browser APIs. See include/SDL.h.
//
// The page's DOM listeners only queue events; the game collects them when
// it polls, so no engine code ever runs inside a DOM callback except the
// sound mixer.
#include "SDL.h"
#include "SDL_image.h"
#include "browser.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <deque>
#include <png.h>
#include <jpeglib.h>
#include <setjmp.h>

static const char * lastError = "";

const SDL_version * SDL_Linked_Version() { static SDL_version v = { 1, 2, 15 }; return &v; }
static Uint32 inited = 0;
int SDL_Init( Uint32 flags ) { inited |= flags; return 0; }
int SDL_InitSubSystem( Uint32 flags ) { inited |= flags; return 0; }
void SDL_QuitSubSystem( Uint32 flags ) { inited &= ~flags; }
Uint32 SDL_WasInit( Uint32 flags ) { return inited & flags; }
void SDL_Quit() { inited = 0; }
const char * SDL_GetError() { return lastError; }
void SDL_ClearError() { lastError = ""; }
void SDL_Delay( Uint32 ms ) { web_Sleep( ms ); }

// ------------------------------------------------------------- Video

static SDL_PixelFormat screenFormat = { 0, 32, 4, 0xff, 0xff00, 0xff0000, 0 };
static SDL_Surface screen = { SDL_OPENGL, &screenFormat, 0, 0, 0, 0 };
static EMSCRIPTEN_WEBGL_CONTEXT_HANDLE gl = 0;
extern void gl1_Init();
extern void gl1_EndFrame();

// The page decides the render size (Module.aaCanvasSize, in device pixels).
EM_JS( void, js_canvas_size, ( int * w, int * h ), {
    const s = Module.aaCanvasSize ? Module.aaCanvasSize() : [Module.canvas.clientWidth, Module.canvas.clientHeight];
    HEAP32[w >> 2] = Math.max( 64, s[0] | 0 );
    HEAP32[h >> 2] = Math.max( 64, s[1] | 0 );
} );

bool web_CanvasSize( int & w, int & h )
{
    js_canvas_size( &w, &h );
    if ( w == screen.w && h == screen.h )
        return false;
    screen.w = w;
    screen.h = h;
    emscripten_set_canvas_element_size( "#canvas", w, h );
    return true;
}

const SDL_VideoInfo * SDL_GetVideoInfo()
{
    static SDL_VideoInfo info;
    info.vfmt = &screenFormat;
    js_canvas_size( &info.current_w, &info.current_h );
    return &info;
}
SDL_Rect ** SDL_ListModes( SDL_PixelFormat *, Uint32 ) { return (SDL_Rect **)-1; }
int SDL_VideoModeOK( int, int, int bpp, Uint32 ) { return bpp; }

// Whatever size the game asks for, it gets the page's.
SDL_Surface * SDL_SetVideoMode( int, int, int, Uint32 )
{
    int w, h;
    web_CanvasSize( w, h );
    if ( !gl )
    {
        EmscriptenWebGLContextAttributes a;
        emscripten_webgl_init_context_attributes( &a );
        a.majorVersion = 2;
        a.alpha = false;
        a.depth = true;
        a.stencil = false;
        a.antialias = true;
        a.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
        gl = emscripten_webgl_create_context( "#canvas", &a );
        if ( gl <= 0 )
        {
            gl = 0;
            lastError = "This browser could not start WebGL 2.";
            return 0;
        }
        emscripten_webgl_make_context_current( gl );
        gl1_Init();
    }
    return &screen;
}
int SDL_GL_SetAttribute( SDL_GLattr, int ) { return 0; }
int SDL_GL_GetAttribute( SDL_GLattr a, int * v ) { *v = a == SDL_GL_DEPTH_SIZE ? 24 : a == SDL_GL_DOUBLEBUFFER ? 1 : 8; return 0; }

// Wait for the next frame. Hidden pages get no animation frames, so a timer
// keeps a multiplayer game (and its connection) going in the background.
EM_ASYNC_JS( void, js_next_frame, (), {
    await new Promise( ( resolve ) => {
        let done = false;
        const go = () => { if ( !done ) { done = true; clearTimeout( timer ); resolve(); } };
        const timer = setTimeout( go, document.hidden ? 30 : 250 );
        if ( !document.hidden ) requestAnimationFrame( go );
    } );
} );
void SDL_GL_SwapBuffers() { gl1_EndFrame(); js_next_frame(); }

void SDL_WM_SetCaption( const char *, const char * ) {}
void SDL_WM_SetIcon( SDL_Surface *, Uint8 * ) {}
int SDL_WM_IconifyWindow() { return 0; }
int SDL_ShowCursor( int ) { return 1; }   // the page hides it while playing
void SDL_WarpMouse( Uint16, Uint16 ) {}

SDL_Surface * SDL_CreateRGBSurface( Uint32 flags, int w, int h, int bpp, Uint32 r, Uint32 g, Uint32 b, Uint32 a )
{
    SDL_Surface * s = new SDL_Surface;
    s->flags = flags;
    s->format = new SDL_PixelFormat{ 0, (Uint8)bpp, (Uint8)( bpp / 8 ), r, g, b, a };
    s->w = w;
    s->h = h;
    s->pitch = ( w * ( bpp / 8 ) + 3 ) & ~3;
    s->pixels = calloc( h, s->pitch );
    return s;
}
void SDL_FreeSurface( SDL_Surface * s )
{
    if ( !s || s == &screen )
        return;
    free( s->pixels );
    delete s->format;
    delete s;
}
// Only ever used to copy: every surface here is already 24 or 32 bit RGB(A).
SDL_Surface * SDL_ConvertSurface( SDL_Surface * s, SDL_PixelFormat *, Uint32 flags )
{
    SDL_Surface * c = SDL_CreateRGBSurface( flags, s->w, s->h, s->format->BitsPerPixel,
                                            s->format->Rmask, s->format->Gmask, s->format->Bmask, s->format->Amask );
    memcpy( c->pixels, s->pixels, (size_t)s->pitch * s->h );
    return c;
}
int SDL_SaveBMP( SDL_Surface *, const char * ) { return -1; }

static SDL_Surface * LoadPNG( const char * file )
{
    png_image img;
    memset( &img, 0, sizeof img );
    img.version = PNG_IMAGE_VERSION;
    if ( !png_image_begin_read_from_file( &img, file ) )
        return 0;
    // The game needs four bytes per pixel to recolour cycles and read fonts.
    img.format = PNG_FORMAT_RGBA;
    SDL_Surface * s = SDL_CreateRGBSurface( 0, img.width, img.height, 32, 0xff, 0xff00, 0xff0000, 0xff000000 );
    if ( !png_image_finish_read( &img, 0, s->pixels, s->pitch, 0 ) )
    {
        SDL_FreeSurface( s );
        return 0;
    }
    return s;
}

struct JpegError { jpeg_error_mgr mgr; jmp_buf jump; };
static void OnJpegError( j_common_ptr c ) { longjmp( reinterpret_cast< JpegError * >( c->err )->jump, 1 ); }
static SDL_Surface * LoadJPEG( const char * file )
{
    FILE * f = fopen( file, "rb" );
    if ( !f )
        return 0;
    jpeg_decompress_struct c;
    JpegError err;
    SDL_Surface * volatile s = 0;
    c.err = jpeg_std_error( &err.mgr );
    err.mgr.error_exit = OnJpegError;
    if ( setjmp( err.jump ) )
    {
        jpeg_destroy_decompress( &c );
        fclose( f );
        SDL_FreeSurface( s );
        return 0;
    }
    jpeg_create_decompress( &c );
    jpeg_stdio_src( &c, f );
    jpeg_read_header( &c, TRUE );
    c.out_color_space = JCS_RGB;
    jpeg_start_decompress( &c );
    s = SDL_CreateRGBSurface( 0, c.output_width, c.output_height, 24, 0xff, 0xff00, 0xff0000, 0 );
    while ( c.output_scanline < c.output_height )
    {
        JSAMPROW row = static_cast< JSAMPLE * >( s->pixels ) + (size_t)s->pitch * c.output_scanline;
        jpeg_read_scanlines( &c, &row, 1 );
    }
    jpeg_finish_decompress( &c );
    jpeg_destroy_decompress( &c );
    fclose( f );
    return s;
}
SDL_Surface * IMG_Load( const char * file )
{
    if ( !file || !*file )
        return 0;
    SDL_Surface * s = LoadPNG( file );
    return s ? s : LoadJPEG( file );
}

// ------------------------------------------------------------ Events

// Listeners push [type, a, b, c, d] onto Module.aaEvents.
//   2 key down / 3 key up: SDL key number, unicode, modifiers
//   4 motion: x, y, dx, dy    5/6 button down/up: button, x, y
//   1 keyboard focus: gained
EM_JS( void, js_listen, (), {
    const canvas = Module.canvas, q = Module.aaEvents = [];
    const named = {
        Backspace: 8, Tab: 9, Enter: 13, Pause: 19, Escape: 27, Space: 32, Delete: 127,
        ArrowUp: 273, ArrowDown: 274, ArrowRight: 275, ArrowLeft: 276, Insert: 277, Home: 278, End: 279, PageUp: 280, PageDown: 281,
        NumLock: 300, CapsLock: 301, ScrollLock: 302, ShiftRight: 303, ShiftLeft: 304, ControlRight: 305, ControlLeft: 306,
        AltRight: 307, AltLeft: 308, MetaRight: 309, MetaLeft: 310, PrintScreen: 316, ContextMenu: 319,
        Numpad0: 256, Numpad1: 257, Numpad2: 258, Numpad3: 259, Numpad4: 260, Numpad5: 261, Numpad6: 262, Numpad7: 263, Numpad8: 264, Numpad9: 265,
        NumpadDecimal: 266, NumpadDivide: 267, NumpadMultiply: 268, NumpadSubtract: 269, NumpadAdd: 270, NumpadEnter: 271, NumpadEqual: 272,
        Minus: 45, Equal: 61, BracketLeft: 91, BracketRight: 93, Backslash: 92, Semicolon: 59, Quote: 39, Backquote: 96,
        Comma: 44, Period: 46, Slash: 47, IntlBackslash: 60
    };
    for ( let i = 0; i < 10; i++ ) named['Digit' + i] = 48 + i;
    for ( let i = 1; i <= 15; i++ ) named['F' + i] = 281 + i;
    // Letters follow the keyboard layout (so WASD/ZQSD presets work);
    // everything else goes by position.
    function sym( e ) {
        if ( e.code.startsWith( 'Key' ) ) {
            const k = e.key.toLowerCase();
            return k.length === 1 && k >= 'a' && k <= 'z' ? k.charCodeAt( 0 ) : e.code.charCodeAt( 3 ) + 32;
        }
        if ( named[e.code] ) return named[e.code];
        const k = e.key.length === 1 ? e.key.toLowerCase().charCodeAt( 0 ) : 0;
        return k > 32 && k < 127 ? k : ( named[e.key] || 0 );
    }
    function unicode( e, s ) {
        if ( e.key.length === 1 ) {
            const c = e.key.charCodeAt( 0 );
            return e.ctrlKey && !e.altKey && c >= 64 && c < 128 ? c & 31 : c;
        }
        return s === 271 ? 13 : s < 128 ? s : 0;
    }
    const mods = ( e ) => ( e.shiftKey ? 1 : 0 ) | ( e.ctrlKey ? 0x40 : 0 ) | ( e.altKey ? 0x100 : 0 ) | ( e.metaKey ? 0x400 : 0 );
    const down = new Map();
    canvas.addEventListener( 'keydown', ( e ) => {
        // Leave the browser its own shortcuts.
        if ( e.metaKey || ( e.ctrlKey && !e.altKey ) || e.code === 'F5' || e.code === 'F11' || e.code === 'F12' ) return;
        e.preventDefault();
        if ( e.repeat || e.isComposing ) return;
        // While riding, Esc lets go of the game (the page then shows its
        // buttons) and Shift+Backspace opens the game's menu. In menus and
        // chat both keys do what the game does with them.
        if ( !Module._aa_in_menu() ) {
            if ( e.code === 'Escape' ) { canvas.blur(); return; }
            if ( e.code === 'Backspace' && e.shiftKey ) { q.push( [2, 27, 27, 0, 0], [3, 27, 0, 0, 0] ); return; }
        }
        const s = sym( e );
        down.set( e.code || e.key, s );
        q.push( [2, s, unicode( e, s ), mods( e ), 0] );
    } );
    window.addEventListener( 'keyup', ( e ) => {
        const id = e.code || e.key;
        if ( !down.has( id ) ) return;
        q.push( [3, down.get( id ), 0, mods( e ), 0] );
        down.delete( id );
    } );
    const release = () => { for ( const s of down.values() ) q.push( [3, s, 0, 0, 0] ); down.clear(); };
    // The game counts as left whenever it doesn't have the keyboard: single
    // player pauses, and in a match the player shows as away.
    canvas.addEventListener( 'blur', () => { release(); q.push( [1, 0, 0, 0, 0] ); } );
    canvas.addEventListener( 'focus', () => q.push( [1, 1, 0, 0, 0] ) );
    const at = ( e ) => {
        const r = canvas.getBoundingClientRect();
        return [Math.max( 0, ( e.clientX - r.left ) * canvas.width / r.width ) | 0, Math.max( 0, ( e.clientY - r.top ) * canvas.height / r.height ) | 0];
    };
    canvas.addEventListener( 'mousemove', ( e ) => { if ( q.length < 200 ) q.push( [4, ...at( e ), e.movementX | 0, e.movementY | 0] ); } );
    const button = ( e ) => e.button + 1;
    canvas.addEventListener( 'mousedown', ( e ) => { canvas.focus(); q.push( [5, button( e ), ...at( e ), 0] ); } );
    window.addEventListener( 'mouseup', ( e ) => { if ( e.target === canvas ) q.push( [6, button( e ), ...at( e ), 0] ); } );
    canvas.addEventListener( 'wheel', ( e ) => {
        e.preventDefault();
        const b = e.deltaY < 0 ? 4 : 5;
        q.push( [5, b, ...at( e ), 0], [6, b, ...at( e ), 0] );
    }, { passive: false } );
} );

EM_JS( int, js_next_event, ( int * out ), {
    const q = Module.aaEvents;
    if ( !q || !q.length ) return 0;
    HEAP32.set( q.shift(), out >> 2 );
    return 1;
} );

static SDL_EventFilter filter = 0;
static std::deque< SDL_Event > pending;
static int buttons = 0;
static bool focused = true;

void SDL_SetEventFilter( SDL_EventFilter f ) { filter = f; }
int SDL_EnableUNICODE( int ) { return 1; }
Uint8 SDL_GetAppState() { return SDL_APPACTIVE | SDL_APPMOUSEFOCUS | ( focused ? SDL_APPINPUTFOCUS : 0 ); }

void SDL_PumpEvents()
{
    static bool listening = false;
    if ( !listening )
    {
        listening = true;
        js_listen();
    }
    int d[5];
    while ( js_next_event( d ) )
    {
        SDL_Event e;
        memset( &e, 0, sizeof e );
        e.type = d[0];
        switch ( d[0] )
        {
        case SDL_ACTIVEEVENT:
            focused = d[1];
            e.active.gain = d[1];
            e.active.state = SDL_APPINPUTFOCUS;
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            e.key.state = d[0] == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
            e.key.keysym.sym = (SDLKey)d[1];
            e.key.keysym.scancode = d[1] & 0xff;
            e.key.keysym.unicode = d[2];
            e.key.keysym.mod = (SDLMod)d[3];
            break;
        case SDL_MOUSEMOTION:
            e.motion.state = buttons;
            e.motion.x = d[1];
            e.motion.y = d[2];
            e.motion.xrel = d[3];
            e.motion.yrel = d[4];
            break;
        default:
            buttons = d[0] == SDL_MOUSEBUTTONDOWN ? buttons | 1 << ( d[1] - 1 ) : buttons & ~( 1 << ( d[1] - 1 ) );
            e.button.button = d[1];
            e.button.state = d[0] == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
            e.button.x = d[2];
            e.button.y = d[3];
            break;
        }
        if ( !filter || filter( &e ) )
            pending.push_back( e );
    }
}

int SDL_PollEvent( SDL_Event * e )
{
    SDL_PumpEvents();
    if ( pending.empty() )
        return 0;
    *e = pending.front();
    pending.pop_front();
    return 1;
}

const char * SDL_GetKeyName( SDLKey k )
{
    static const char * const kp[] = { "[0]", "[1]", "[2]", "[3]", "[4]", "[5]", "[6]", "[7]", "[8]", "[9]", "[.]", "[/]", "[*]", "[-]", "[+]", "enter", "equals",
                                       "up", "down", "right", "left", "insert", "home", "end", "page up", "page down" };
    static const char * const mod[] = { "numlock", "caps lock", "scroll lock", "right shift", "left shift", "right ctrl", "left ctrl", "right alt", "left alt", "right meta", "left meta" };
    static char buf[8];
    switch ( k )
    {
    case SDLK_BACKSPACE: return "backspace";
    case SDLK_TAB: return "tab";
    case SDLK_RETURN: return "return";
    case SDLK_PAUSE: return "pause";
    case SDLK_ESCAPE: return "escape";
    case SDLK_SPACE: return "space";
    case SDLK_DELETE: return "delete";
    case SDLK_PRINT: return "print screen";
    case SDLK_MENU: return "menu";
    default: break;
    }
    if ( k > 32 && k < 127 )
    {
        buf[0] = k;
        buf[1] = 0;
        return buf;
    }
    if ( k >= SDLK_KP0 && k <= SDLK_PAGEDOWN )
        return kp[k - SDLK_KP0];
    if ( k >= SDLK_F1 && k <= SDLK_F15 )
    {
        snprintf( buf, sizeof buf, "f%d", k - SDLK_F1 + 1 );
        return buf;
    }
    if ( k >= SDLK_NUMLOCK && k <= SDLK_LMETA )
        return mod[k - SDLK_NUMLOCK];
    return "unknown key";
}

// ------------------------------------------------------------- Sound

SDL_RWops * SDL_RWFromFile( const char * file, const char * mode )
{
    FILE * f = file && *file ? fopen( file, mode ) : 0;
    return f ? new SDL_RWops{ f } : 0;
}

static Uint32 Le( const Uint8 * p, int n )
{
    Uint32 v = 0;
    while ( n-- )
        v = v << 8 | p[n];
    return v;
}

SDL_AudioSpec * SDL_LoadWAV_RW( SDL_RWops * rw, int, SDL_AudioSpec * spec, Uint8 ** buf, Uint32 * len )
{
    FILE * f = rw->f;
    delete rw;
    Uint8 h[40];
    bool haveFormat = false, ok = false;
    memset( spec, 0, sizeof *spec );
    if ( fread( h, 1, 12, f ) == 12 && !memcmp( h, "RIFF", 4 ) && !memcmp( h + 8, "WAVE", 4 ) )
    {
        while ( !ok && fread( h, 1, 8, f ) == 8 )
        {
            Uint32 size = Le( h + 4, 4 );
            if ( !memcmp( h, "fmt ", 4 ) && size >= 16 && fread( h, 1, 16, f ) == 16 )
            {
                int bits = Le( h + 14, 2 );
                haveFormat = Le( h, 2 ) == 1 && ( bits == 8 || bits == 16 );
                spec->channels = Le( h + 2, 2 );
                spec->freq = Le( h + 4, 4 );
                spec->format = bits == 8 ? AUDIO_U8 : AUDIO_S16LSB;
                fseek( f, ( size + 1 & ~1u ) - 16, SEEK_CUR );
            }
            else if ( !memcmp( h, "data", 4 ) && haveFormat )
            {
                *buf = static_cast< Uint8 * >( malloc( size + 4 ) );
                *len = fread( *buf, 1, size, f );
                ok = true;
            }
            else
                fseek( f, size + 1 & ~1u, SEEK_CUR );
        }
    }
    fclose( f );
    return ok ? spec : 0;
}
void SDL_FreeWAV( Uint8 * b ) { free( b ); }
int SDL_BuildAudioCVT( SDL_AudioCVT *, Uint16, Uint8, int, Uint16, Uint8, int ) { return -1; }
int SDL_ConvertAudio( SDL_AudioCVT * ) { return -1; }

static SDL_AudioSpec audio;
static bool paused = true;
static int locks = 0;

// Called from the audio node: fills an interleaved 16 bit stereo buffer.
extern "C" EMSCRIPTEN_KEEPALIVE int aa_mix( Uint8 * stream, int len )
{
    memset( stream, 0, len );
    if ( paused || locks || !audio.callback )
        return 0;
    audio.callback( audio.userdata, stream, len );
    return 1;
}

// Returns the browser's sample rate, or 0 without sound.
EM_JS( int, js_open_audio, ( int frames ), {
    try {
        const ctx = Module.aaAudio || ( Module.aaAudio = new AudioContext( { latencyHint: 'interactive' } ) );
        const resume = () => { if ( ctx.state === 'suspended' ) ctx.resume(); };
        for ( const ev of ['pointerdown', 'keydown', 'touchstart'] ) document.addEventListener( ev, resume, { capture: true } );
        const node = ctx.createScriptProcessor( frames, 0, 2 );
        const bytes = frames * 4, buf = _malloc( bytes );
        node.onaudioprocess = ( e ) => {
            const l = e.outputBuffer.getChannelData( 0 ), r = e.outputBuffer.getChannelData( 1 );
            if ( !Module._aa_mix( buf, bytes ) ) { l.fill( 0 ); r.fill( 0 ); return; }
            for ( let i = 0, p = buf >> 1; i < frames; i++ ) { l[i] = HEAP16[p++] / 32768; r[i] = HEAP16[p++] / 32768; }
        };
        node.connect( ctx.destination );
        Module.aaAudioNode = node;
        return ctx.sampleRate;
    } catch ( e ) { console.warn( 'No sound:', e ); return 0; }
} );
EM_JS( void, js_close_audio, (), {
    if ( Module.aaAudioNode ) { Module.aaAudioNode.disconnect(); Module.aaAudioNode.onaudioprocess = null; Module.aaAudioNode = null; }
} );

int SDL_OpenAudio( SDL_AudioSpec * desired, SDL_AudioSpec * obtained )
{
    int rate = js_open_audio( 1024 );
    if ( !rate )
    {
        lastError = "No sound available.";
        return -1;
    }
    audio = *desired;
    audio.freq = rate;
    audio.samples = 1024;
    audio.format = AUDIO_S16SYS;
    audio.channels = 2;
    paused = true;
    if ( obtained )
        *obtained = audio;
    return 0;
}
void SDL_CloseAudio() { js_close_audio(); audio.callback = 0; paused = true; }
void SDL_PauseAudio( int p ) { paused = p; }
// The mixer shares the page's one thread, but the game may hold this lock
// across a frame wait, when the mixer could run.
void SDL_LockAudio() { ++locks; }
void SDL_UnlockAudio() { if ( locks ) --locks; }
