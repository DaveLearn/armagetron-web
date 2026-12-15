// What the engine itself calls in the browser port.
#ifndef AA_WEB_BROWSER_H
#define AA_WEB_BROWSER_H
#include <netinet/in.h>

// Let the browser run for up to ms milliseconds (never blocks the page).
void web_Sleep( double ms );
// Wait until a packet is queued, for at most ms milliseconds.
bool web_WaitForPacket( double ms );
// Packet bridge (Module.qznet, see web/qznet.js). Receive returns -1 with
// errno = EWOULDBLOCK when nothing is queued, like a non-blocking socket.
int web_SendTo( const void * buf, int len, sockaddr const * to );
int web_RecvFrom( void * buf, int len, sockaddr * from );
void web_LocalAddress( sockaddr * addr );
// Next queued console command for the server; false if there is none.
bool web_NextCommand( char * buf, int len );
// Size the canvas should render at; true if it changed since the last call.
bool web_CanvasSize( int & w, int & h );
// Address given to join on startup ("a.b.c.d:port"), or "".
void web_JoinAddress( char * buf, int len );
// The player left the game; its settings have been saved.
void web_Quit();
#endif
