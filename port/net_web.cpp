// Waiting and packets in the browser, shared by the client and the server.
//
// Browsers can't use UDP. Packets go through a JavaScript bridge instead,
// Module.qznet, which the page sets up (web/qznet.js): it routes them
// between the engine instances on the page, the host's server Worker and
// other players over WebRTC data channels. Addresses are virtual
// "a.b.c.d:port" strings that the page assigns.
//
//   Module.qznet.send(addr, Uint8Array)          packet out
//   Module.qznet.inbox: [{from: addr, data}]     packets in
//   Module.qznet.localAddr                       this instance's address
//   Module.qznet.wake()                          set here while waiting: the
//                                                page calls it on arrival
#include "browser.h"
#include <emscripten.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

void web_Sleep( double ms ) { emscripten_sleep( ms < 1 ? 1 : (unsigned int)ms ); }

EM_JS( int, js_have_packet, (), { return Module.qznet && Module.qznet.inbox.length ? 1 : 0; } );
EM_ASYNC_JS( void, js_wait_packet, ( double ms ), {
    const net = Module.qznet;
    await new Promise( ( resolve ) => {
        const done = () => { clearTimeout( timer ); if ( net ) net.wake = null; resolve(); };
        const timer = setTimeout( done, ms );
        if ( net ) net.wake = done;
    } );
} );
bool web_WaitForPacket( double ms )
{
    if ( !js_have_packet() )
        js_wait_packet( ms );
    return js_have_packet();
}

EM_JS( void, js_send, ( const char * to, const void * buf, int len ), {
    const net = Module.qznet;
    if ( net ) net.send( UTF8ToString( to ), HEAPU8.slice( buf, buf + len ) );
} );
// Copies the next packet into buf and returns its length (0 = none).
EM_JS( int, js_recv, ( void * buf, int max, unsigned char * ip, int * port ), {
    const net = Module.qznet;
    while ( net && net.inbox.length ) {
        const p = net.inbox.shift();
        const m = p.from.split( ':' ).join( '.' ).split( '.' ).map( Number );
        if ( m.length !== 5 || !p.data.length || p.data.length > max ) continue;
        HEAPU8.set( p.data, buf );
        for ( let i = 0; i < 4; i++ ) HEAPU8[ip + i] = m[i];
        HEAP32[port >> 2] = m[4];
        return p.data.length;
    }
    return 0;
} );
EM_JS( void, js_local, ( char * buf, int len ), {
    stringToUTF8( ( Module.qznet && Module.qznet.localAddr ) || '127.0.0.1:4534', buf, len );
} );

int web_SendTo( const void * buf, int len, sockaddr const * to )
{
    sockaddr_in const * a = reinterpret_cast< sockaddr_in const * >( to );
    unsigned char const * ip = reinterpret_cast< unsigned char const * >( &a->sin_addr );
    char s[32];
    snprintf( s, sizeof s, "%d.%d.%d.%d:%d", ip[0], ip[1], ip[2], ip[3], ntohs( a->sin_port ) );
    js_send( s, buf, len );
    return len;
}
int web_RecvFrom( void * buf, int len, sockaddr * from )
{
    sockaddr_in * a = reinterpret_cast< sockaddr_in * >( from );
    int port = 0;
    int n = js_recv( buf, len, reinterpret_cast< unsigned char * >( &a->sin_addr ), &port );
    if ( !n )
    {
        errno = EWOULDBLOCK;
        return -1;
    }
    a->sin_family = AF_INET;
    a->sin_port = htons( port );
    return n;
}
void web_LocalAddress( sockaddr * addr )
{
    char s[32];
    js_local( s, sizeof s );
    int a = 0, b = 0, c = 0, d = 0, p = 0;
    sscanf( s, "%d.%d.%d.%d:%d", &a, &b, &c, &d, &p );
    sockaddr_in * in = reinterpret_cast< sockaddr_in * >( addr );
    in->sin_family = AF_INET;
    in->sin_addr.s_addr = htonl( (unsigned)a << 24 | b << 16 | c << 8 | d );
    in->sin_port = htons( p );
}

EM_JS( int, js_command, ( char * buf, int len ), {
    const q = Module.aaCommands;
    if ( !q || !q.length ) return 0;
    stringToUTF8( q.shift(), buf, len );
    return 1;
} );
bool web_NextCommand( char * buf, int len ) { return js_command( buf, len ); }
EM_JS( void, js_join, ( char * buf, int len ), { stringToUTF8( Module.aaJoin || '', buf, len ); } );
void web_JoinAddress( char * buf, int len ) { js_join( buf, len ); }

EM_JS( void, js_quit, (), { if ( Module.aaQuit ) Module.aaQuit(); } );
void web_Quit() { js_quit(); }
