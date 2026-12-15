// The fixed-function OpenGL 1.x subset Armagetron Advanced uses, on WebGL 2.
//
// Vertices collect in one batch that is drawn when some state actually
// changes, so runs of glBegin/glEnd with the same state (text, walls) become
// one draw call. Everything the old pipeline computed per vertex (matrices,
// lighting) or per fragment (texture, alpha test, fog) is in one shader.
//
// Not implemented, because nothing visible depends on it: flat shading,
// texture coordinate generation (set up by the game but never switched on),
// and polygon offset for lines and points.
#include "SDL_opengl.h"
#include <functional>
#include <math.h>
#include <memory>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <vector>

// The real WebGL 2 entry points: lift our macros off the shared names.
#undef glEnable
#undef glDisable
#undef glBlendFunc
#undef glDepthFunc
#undef glDepthMask
#undef glFrontFace
#undef glPolygonOffset
#undef glViewport
#undef glClearColor
#undef glClear
#undef glFlush
#undef glFinish
#undef glGetError
#undef glGetString
#undef glReadPixels
#undef glGenTextures
#undef glDeleteTextures
#undef glBindTexture
#undef glTexParameteri
#undef glDrawArrays
#undef glDrawElements
#undef glGetFloatv
#undef glHint
#include <GLES3/gl3.h>
#include <emscripten/html5.h>

// --------------------------------------------------------- Matrices

struct Mat
{
    float m[16];
    bool operator==( const Mat & o ) const { return !memcmp( m, o.m, sizeof m ); }
};
static const Mat identity = { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } };
static Mat Mul( const Mat & a, const Mat & b )
{
    Mat r;
    for ( int c = 0; c < 4; c++ )
        for ( int i = 0; i < 4; i++ )
            r.m[c * 4 + i] = a.m[i] * b.m[c * 4] + a.m[4 + i] * b.m[c * 4 + 1] + a.m[8 + i] * b.m[c * 4 + 2] + a.m[12 + i] * b.m[c * 4 + 3];
    return r;
}

// ------------------------------------------------------------ State

struct Vertex
{
    float pos[4];
    float tex[3];   // s, t, q
    float normal[3];
    GLubyte color[4];
};

struct State   // what the shader needs; compared to decide when to draw
{
    Mat mv = identity, proj = identity, tex = identity;
    GLuint texture = 0;
    bool textured = false, lighting = false, light[2] = { false, false }, alphaTest = false, fog = false;
    float alphaRef = 0;
    float fogDensity = 1, fogColor[3] = { 0, 0, 0 };
    float lightPos[2][4] = { { 0, 0, 1, 0 }, { 0, 0, 1, 0 } };
    float lightDiffuse[2][4] = {}, lightSpecular[2][4] = {};
    float matDiffuse[4] = { .8f, .8f, .8f, 1 }, matSpecular[4] = { 0, 0, 0, 1 };
};
static State st;
static Vertex cur = { { 0, 0, 0, 1 }, { 0, 0, 1 }, { 0, 0, 1 }, { 255, 255, 255, 255 } };

static std::vector< Mat > stacks[3];
static GLenum matrixMode = GL_MODELVIEW;
static Mat & Top() { return matrixMode == GL_PROJECTION ? st.proj : matrixMode == GL_TEXTURE ? st.tex : st.mv; }
static std::vector< Mat > & Stack() { return stacks[matrixMode == GL_PROJECTION ? 1 : matrixMode == GL_TEXTURE ? 2 : 0]; }

static std::vector< Vertex > batch;   // triangles, lines or points waiting to be drawn
static GLenum batchMode = GL_TRIANGLES;
static std::vector< Vertex > prim;    // the current glBegin block
static GLenum primMode = 0;

static GLuint program = 0, vao = 0;
static const int BUFFERS = 64;
static GLuint buffers[BUFFERS];
static int nextBuffer = 0;
static struct { GLint mv, proj, tex, textured, lighting, light, alphaTest, fog, fogColor, lightPos, lightDiffuse, lightSpecular, matDiffuse, matSpecular, normalMat; } u;
static bool sentValid = false;
static State sent;
static float anisotropy = 0;

// ---------------------------------------------------- Display lists

// A list is a sequence of recorded calls; drawing in it is captured as
// ready-made batches in object space.
typedef std::vector< std::function< void() > > List;
static std::unordered_map< GLuint, List > lists;
static GLuint nextList = 1, recording = 0;
static bool executeToo = true;

// Records the call if a list is open. True if it should also run now.
template< class F > static bool Record( const F & f )
{
    if ( !recording )
        return true;
    lists[recording].push_back( f );
    return executeToo;
}

// ---------------------------------------------------------- Shaders

static const char * vsSource = R"(#version 300 es
precision highp float;
layout(location=0) in vec4 aPos;
layout(location=1) in vec3 aTex;
layout(location=2) in vec3 aNormal;
layout(location=3) in vec4 aColor;
uniform mat4 uMv, uProj, uTex;
uniform mat3 uNormalMat;
uniform bool uLighting;
uniform vec2 uLight;
uniform vec4 uLightPos[2], uLightDiffuse[2], uLightSpecular[2], uMatDiffuse, uMatSpecular;
out vec4 vColor;
out vec3 vTex;
out vec2 vEye;
void main() {
    vec4 eye = uMv * aPos;
    gl_Position = uProj * eye;
    gl_PointSize = 2.0;
    vEye = eye.zw;
    vTex = (uTex * vec4(aTex.xy, 0.0, aTex.z)).xyw;
    if (uLighting) {
        // Default ambient (0.2 scene x 0.2 material). Normals are not
        // renormalised and shininess is 0, exactly as the game leaves them.
        vec3 n = uNormalMat * aNormal, c = vec3(0.04);
        for (int i = 0; i < 2; i++) {
            vec3 l = uLightPos[i].w == 0.0 ? uLightPos[i].xyz : uLightPos[i].xyz / uLightPos[i].w - eye.xyz / eye.w;
            float d = max(dot(n, normalize(l)), 0.0);
            c += uLight[i] * (d * uLightDiffuse[i].rgb * uMatDiffuse.rgb + (d > 0.0 ? uLightSpecular[i].rgb * uMatSpecular.rgb : vec3(0.0)));
        }
        vColor = vec4(min(c, 1.0), uMatDiffuse.a);
    } else vColor = aColor;
})";
static const char * fsSource = R"(#version 300 es
precision highp float;
uniform sampler2D uSampler;
uniform bool uTextured;
uniform vec2 uAlphaTest;   // on, reference
uniform vec2 uFog;         // on, density
uniform vec3 uFogColor;
in vec4 vColor;
in vec3 vTex;
in vec2 vEye;
out vec4 color;
void main() {
    vec4 c = vColor;
    if (uTextured) c *= textureProj(uSampler, vTex);
    if (uAlphaTest.x > 0.0 && c.a <= uAlphaTest.y) discard;
    if (uFog.x > 0.0) c.rgb = mix(uFogColor, c.rgb, clamp(exp(-uFog.y * abs(vEye.x / vEye.y)), 0.0, 1.0));
    color = c;
})";

static GLuint Compile( GLenum type, const char * source )
{
    GLuint s = glCreateShader( type );
    glShaderSource( s, 1, &source, 0 );
    glCompileShader( s );
    GLint ok = 0;
    glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
    if ( !ok )
    {
        char log[2000];
        glGetShaderInfoLog( s, sizeof log, 0, log );
        fprintf( stderr, "Shader error: %s\n", log );
    }
    return s;
}

void gl1_Init()
{
    program = glCreateProgram();
    glAttachShader( program, Compile( GL_VERTEX_SHADER, vsSource ) );
    glAttachShader( program, Compile( GL_FRAGMENT_SHADER, fsSource ) );
    glLinkProgram( program );
    glUseProgram( program );
#define U( field, name ) u.field = glGetUniformLocation( program, name )
    U( mv, "uMv" ); U( proj, "uProj" ); U( tex, "uTex" ); U( normalMat, "uNormalMat" );
    U( textured, "uTextured" ); U( lighting, "uLighting" ); U( light, "uLight" );
    U( alphaTest, "uAlphaTest" ); U( fog, "uFog" ); U( fogColor, "uFogColor" );
    U( lightPos, "uLightPos" ); U( lightDiffuse, "uLightDiffuse" ); U( lightSpecular, "uLightSpecular" );
    U( matDiffuse, "uMatDiffuse" ); U( matSpecular, "uMatSpecular" );
#undef U
    glGenVertexArrays( 1, &vao );
    glBindVertexArray( vao );
    glGenBuffers( BUFFERS, buffers );
    for ( int i = 0; i < 4; i++ )
        glEnableVertexAttribArray( i );
    sentValid = false;
    if ( emscripten_webgl_enable_extension( emscripten_webgl_get_current_context(), "EXT_texture_filter_anisotropic" ) )
        glGetFloatv( 0x84FF, &anisotropy );
    if ( anisotropy > 8 )
        anisotropy = 8;
}

// --------------------------------------------------------- Drawing

static void SendState()
{
#define CHANGED( field ) ( !sentValid || memcmp( &sent.field, &st.field, sizeof st.field ) )
    if ( CHANGED( mv ) )
    {
        glUniformMatrix4fv( u.mv, 1, GL_FALSE, st.mv.m );
        sent.mv = st.mv;
        sent.lighting = !st.lighting;   // the normal matrix depends on it
    }
    if ( CHANGED( lighting ) )
    {
        glUniform1i( u.lighting, st.lighting );
        if ( st.lighting )
        {
            // Inverse transpose of the upper 3x3 (cofactors / determinant).
            const float * m = st.mv.m;
            float c[9] = { m[5] * m[10] - m[6] * m[9], m[6] * m[8] - m[4] * m[10], m[4] * m[9] - m[5] * m[8],
                           m[2] * m[9] - m[1] * m[10], m[0] * m[10] - m[2] * m[8], m[1] * m[8] - m[0] * m[9],
                           m[1] * m[6] - m[2] * m[5], m[2] * m[4] - m[0] * m[6], m[0] * m[5] - m[1] * m[4] };
            float det = m[0] * c[0] + m[1] * c[1] + m[2] * c[2];
            if ( det != 0 )
                for ( float & x : c )
                    x /= det;
            glUniformMatrix3fv( u.normalMat, 1, GL_FALSE, c );
        }
    }
    if ( CHANGED( proj ) ) glUniformMatrix4fv( u.proj, 1, GL_FALSE, st.proj.m );
    if ( CHANGED( tex ) ) glUniformMatrix4fv( u.tex, 1, GL_FALSE, st.tex.m );
    if ( CHANGED( texture ) ) glBindTexture( GL_TEXTURE_2D, st.texture );
    if ( CHANGED( textured ) ) glUniform1i( u.textured, st.textured );
    if ( CHANGED( light ) ) glUniform2f( u.light, st.light[0], st.light[1] );
    if ( CHANGED( alphaTest ) || CHANGED( alphaRef ) ) glUniform2f( u.alphaTest, st.alphaTest, st.alphaRef );
    if ( CHANGED( fog ) || CHANGED( fogDensity ) ) glUniform2f( u.fog, st.fog, st.fogDensity );
    if ( CHANGED( fogColor ) ) glUniform3fv( u.fogColor, 1, st.fogColor );
    if ( CHANGED( lightPos ) ) glUniform4fv( u.lightPos, 2, st.lightPos[0] );
    if ( CHANGED( lightDiffuse ) ) glUniform4fv( u.lightDiffuse, 2, st.lightDiffuse[0] );
    if ( CHANGED( lightSpecular ) ) glUniform4fv( u.lightSpecular, 2, st.lightSpecular[0] );
    if ( CHANGED( matDiffuse ) ) glUniform4fv( u.matDiffuse, 1, st.matDiffuse );
    if ( CHANGED( matSpecular ) ) glUniform4fv( u.matSpecular, 1, st.matSpecular );
#undef CHANGED
    sent = st;
    sentValid = true;
}

static void Attributes()
{
    glVertexAttribPointer( 0, 4, GL_FLOAT, GL_FALSE, sizeof( Vertex ), (void *)offsetof( Vertex, pos ) );
    glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, sizeof( Vertex ), (void *)offsetof( Vertex, tex ) );
    glVertexAttribPointer( 2, 3, GL_FLOAT, GL_FALSE, sizeof( Vertex ), (void *)offsetof( Vertex, normal ) );
    glVertexAttribPointer( 3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof( Vertex ), (void *)offsetof( Vertex, color ) );
}

static void Flush()
{
    if ( batch.empty() )
        return;
    SendState();
    glBindBuffer( GL_ARRAY_BUFFER, buffers[nextBuffer] );
    nextBuffer = ( nextBuffer + 1 ) % BUFFERS;
    glBufferData( GL_ARRAY_BUFFER, batch.size() * sizeof( Vertex ), batch.data(), GL_STREAM_DRAW );
    Attributes();
    glDrawArrays( batchMode, 0, batch.size() );
    batch.clear();
}

void gl1_EndFrame()
{
    Flush();
}

// Turns any primitive into plain triangles, lines or points.
static GLenum Expand( GLenum mode, const std::vector< Vertex > & v, std::vector< Vertex > & out )
{
    size_t n = v.size();
    auto tri = [&]( size_t a, size_t b, size_t c ) { out.push_back( v[a] ); out.push_back( v[b] ); out.push_back( v[c] ); };
    switch ( mode )
    {
    case GL_POINTS:
        out.insert( out.end(), v.begin(), v.end() );
        return GL_POINTS;
    case GL_LINES:
        out.insert( out.end(), v.begin(), v.end() - n % 2 );
        return GL_LINES;
    case GL_LINE_STRIP:
    case GL_LINE_LOOP:
        for ( size_t i = 0; i + 1 < n; i++ )
        {
            out.push_back( v[i] );
            out.push_back( v[i + 1] );
        }
        if ( mode == GL_LINE_LOOP && n > 2 )
        {
            out.push_back( v[n - 1] );
            out.push_back( v[0] );
        }
        return GL_LINES;
    case GL_TRIANGLES:
        out.insert( out.end(), v.begin(), v.end() - n % 3 );
        break;
    case GL_TRIANGLE_STRIP:
    case GL_QUAD_STRIP:
        if ( mode == GL_QUAD_STRIP )
            n &= ~(size_t)1;
        for ( size_t i = 0; i + 2 < n; i++ )
            i & 1 ? tri( i + 1, i, i + 2 ) : tri( i, i + 1, i + 2 );
        break;
    case GL_TRIANGLE_FAN:
        for ( size_t i = 1; i + 1 < n; i++ )
            tri( 0, i, i + 1 );
        break;
    case GL_QUADS:
        for ( size_t i = 0; i + 3 < n; i += 4 )
        {
            tri( i, i + 1, i + 2 );
            tri( i, i + 2, i + 3 );
        }
        break;
    }
    return GL_TRIANGLES;
}

static void Draw( GLenum mode, const std::vector< Vertex > & v )
{
    if ( v.empty() )
        return;
    GLenum plain = mode == GL_POINTS ? GL_POINTS : mode <= GL_LINE_STRIP ? GL_LINES : GL_TRIANGLES;
    if ( plain != batchMode )
        Flush();
    batchMode = plain;
    Expand( mode, v, batch );
    if ( batch.size() > 20000 )
        Flush();
}

// Draws now, records into the open display list, or both.
static void Submit( GLenum mode, std::vector< Vertex > & v )
{
    if ( recording )
    {
        struct Saved
        {
            std::vector< Vertex > v;
            GLenum mode;
            GLuint buffer = 0;
            ~Saved() { if ( buffer ) glDeleteBuffers( 1, &buffer ); }
        };
        auto s = std::make_shared< Saved >();
        s->mode = Expand( mode, v, s->v );
        lists[recording].push_back( [s] {
            if ( s->v.size() < 100 )
            {
                Draw( s->mode, s->v );   // small: join the batch
                return;
            }
            Flush();
            SendState();
            if ( !s->buffer )
            {
                glGenBuffers( 1, &s->buffer );
                glBindBuffer( GL_ARRAY_BUFFER, s->buffer );
                glBufferData( GL_ARRAY_BUFFER, s->v.size() * sizeof( Vertex ), s->v.data(), GL_STATIC_DRAW );
            }
            else
                glBindBuffer( GL_ARRAY_BUFFER, s->buffer );
            Attributes();
            glDrawArrays( s->mode, 0, s->v.size() );
        } );
        if ( !executeToo )
            return;
    }
    Draw( mode, v );
}

// ------------------------------------------------- Immediate mode

void gl1_Begin( GLenum mode ) { primMode = mode; prim.clear(); }
void gl1_End() { Submit( primMode, prim ); prim.clear(); }
void gl1_Vertex4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w )
{
    cur.pos[0] = x; cur.pos[1] = y; cur.pos[2] = z; cur.pos[3] = w;
    prim.push_back( cur );
}
void gl1_Vertex3f( GLfloat x, GLfloat y, GLfloat z ) { gl1_Vertex4f( x, y, z, 1 ); }
void gl1_Vertex3fv( const GLfloat * v ) { gl1_Vertex4f( v[0], v[1], v[2], 1 ); }
void gl1_Vertex2f( GLfloat x, GLfloat y ) { gl1_Vertex4f( x, y, 0, 1 ); }
void gl1_TexCoord4f( GLfloat s, GLfloat t, GLfloat, GLfloat q ) { cur.tex[0] = s; cur.tex[1] = t; cur.tex[2] = q; }
void gl1_TexCoord3f( GLfloat s, GLfloat t, GLfloat ) { gl1_TexCoord4f( s, t, 0, 1 ); }
void gl1_TexCoord3fv( const GLfloat * v ) { gl1_TexCoord4f( v[0], v[1], 0, 1 ); }
void gl1_TexCoord2f( GLfloat s, GLfloat t ) { gl1_TexCoord4f( s, t, 0, 1 ); }
void gl1_TexCoord2d( double s, double t ) { gl1_TexCoord4f( s, t, 0, 1 ); }
static GLubyte Byte( float f ) { return f <= 0 ? 0 : f >= 1 ? 255 : (GLubyte)( f * 255 + .5f ); }   // NaN becomes 255
void gl1_Color4f( GLfloat r, GLfloat g, GLfloat b, GLfloat a )
{
    // Outside glBegin the current colour is state a display list must replay.
    GLubyte c[4] = { Byte( r ), Byte( g ), Byte( b ), Byte( a ) };
    memcpy( cur.color, c, 4 );
    if ( recording )
    {
        Vertex v = cur;
        lists[recording].push_back( [v] { memcpy( cur.color, v.color, 4 ); } );
    }
}
void gl1_Color4fv( const GLfloat * v ) { gl1_Color4f( v[0], v[1], v[2], v[3] ); }
void gl1_Color3f( GLfloat r, GLfloat g, GLfloat b ) { gl1_Color4f( r, g, b, 1 ); }
void gl1_Color3fv( const GLfloat * v ) { gl1_Color4f( v[0], v[1], v[2], 1 ); }
void gl1_Normal3f( GLfloat x, GLfloat y, GLfloat z ) { cur.normal[0] = x; cur.normal[1] = y; cur.normal[2] = z; }
void gl1_Normal3fv( const GLfloat * v ) { gl1_Normal3f( v[0], v[1], v[2] ); }
void gl1_Rectf( GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2 )
{
    gl1_Begin( GL_QUADS );
    gl1_Vertex2f( x1, y1 );
    gl1_Vertex2f( x2, y1 );
    gl1_Vertex2f( x2, y2 );
    gl1_Vertex2f( x1, y2 );
    gl1_End();
}

// --------------------------------------------------- Matrix calls

static void SetTop( const Mat & m )
{
    if ( Top() == m )
        return;
    Flush();
    Top() = m;
}
void gl1_MatrixMode( GLenum m ) { if ( Record( [m] { matrixMode = m; } ) ) matrixMode = m; }
void gl1_LoadMatrixf( const GLfloat * f )
{
    Mat m;
    memcpy( m.m, f, sizeof m.m );
    if ( Record( [m] { SetTop( m ); } ) )
        SetTop( m );
}
void gl1_LoadIdentity() { gl1_LoadMatrixf( identity.m ); }
void gl1_MultMatrixf( const GLfloat * f )
{
    Mat m;
    memcpy( m.m, f, sizeof m.m );
    if ( Record( [m] { SetTop( Mul( Top(), m ) ); } ) )
        SetTop( Mul( Top(), m ) );
}
void gl1_MultMatrixd( const double * d )
{
    float f[16];
    for ( int i = 0; i < 16; i++ )
        f[i] = d[i];
    gl1_MultMatrixf( f );
}
static void Push() { if ( Stack().size() < 256 ) Stack().push_back( Top() ); }
static void Pop()
{
    if ( Stack().empty() )
        return;
    Mat m = Stack().back();
    Stack().pop_back();
    SetTop( m );
}
void gl1_PushMatrix() { if ( Record( Push ) ) Push(); }
void gl1_PopMatrix() { if ( Record( Pop ) ) Pop(); }
void gl1_Translatef( GLfloat x, GLfloat y, GLfloat z )
{
    float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1 };
    gl1_MultMatrixf( m );
}
void gl1_Scalef( GLfloat x, GLfloat y, GLfloat z )
{
    float m[16] = { x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1 };
    gl1_MultMatrixf( m );
}
void gl1_Rotatef( GLfloat a, GLfloat x, GLfloat y, GLfloat z )
{
    float l = sqrtf( x * x + y * y + z * z );
    if ( l == 0 )
        return;
    x /= l; y /= l; z /= l;
    float c = cosf( a * (float)M_PI / 180 ), s = sinf( a * (float)M_PI / 180 ), k = 1 - c;
    float m[16] = { x * x * k + c, y * x * k + z * s, x * z * k - y * s, 0,
                    x * y * k - z * s, y * y * k + c, y * z * k + x * s, 0,
                    x * z * k + y * s, y * z * k - x * s, z * z * k + c, 0, 0, 0, 0, 1 };
    gl1_MultMatrixf( m );
}
void gl1_Ortho( double l, double r, double b, double t, double n, double f )
{
    double m[16] = { 2 / ( r - l ), 0, 0, 0, 0, 2 / ( t - b ), 0, 0, 0, 0, -2 / ( f - n ), 0,
                     -( r + l ) / ( r - l ), -( t + b ) / ( t - b ), -( f + n ) / ( f - n ), 1 };
    gl1_MultMatrixd( m );
}
void gl1_Frustum( double l, double r, double b, double t, double n, double f )
{
    double m[16] = { 2 * n / ( r - l ), 0, 0, 0, 0, 2 * n / ( t - b ), 0, 0,
                     ( r + l ) / ( r - l ), ( t + b ) / ( t - b ), -( f + n ) / ( f - n ), -1, 0, 0, -2 * f * n / ( f - n ), 0 };
    gl1_MultMatrixd( m );
}
void gl1_LookAt( double ex, double ey, double ez, double cx, double cy, double cz, double ux, double uy, double uz )
{
    double f[3] = { cx - ex, cy - ey, cz - ez }, l = sqrt( f[0] * f[0] + f[1] * f[1] + f[2] * f[2] );
    for ( double & v : f ) v /= l;
    double s[3] = { f[1] * uz - f[2] * uy, f[2] * ux - f[0] * uz, f[0] * uy - f[1] * ux };
    l = sqrt( s[0] * s[0] + s[1] * s[1] + s[2] * s[2] );
    for ( double & v : s ) v /= l;
    double up[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0] };
    double m[16] = { s[0], up[0], -f[0], 0, s[1], up[1], -f[1], 0, s[2], up[2], -f[2], 0, 0, 0, 0, 1 };
    gl1_MultMatrixd( m );
    gl1_Translatef( -ex, -ey, -ez );
}

// ------------------------------------------------------ State calls

template< class T > static void Set( T & slot, T v )
{
    if ( slot == v )
        return;
    Flush();
    slot = v;
}
static void SetArray( float * slot, const float * v, int n )
{
    if ( !memcmp( slot, v, n * sizeof( float ) ) )
        return;
    Flush();
    memcpy( slot, v, n * sizeof( float ) );
}

static void Able( GLenum cap, bool on )
{
    static std::unordered_map< GLenum, bool > real;
    switch ( cap )
    {
    case GL_TEXTURE_2D: Set( st.textured, on ); break;
    case GL_LIGHTING: Set( st.lighting, on ); break;
    case GL_LIGHT0: Set( st.light[0], on ); break;
    case GL_LIGHT1: Set( st.light[1], on ); break;
    case GL_ALPHA_TEST: Set( st.alphaTest, on ); break;
    case GL_FOG: Set( st.fog, on ); break;
    case GL_BLEND:
    case GL_CULL_FACE:
    case GL_DEPTH_TEST:
    case GL_DITHER:
    case GL_POLYGON_OFFSET_FILL:
    {
        auto it = real.find( cap );
        if ( it != real.end() && it->second == on )
            break;
        Flush();
        real[cap] = on;
        on ? glEnable( cap ) : glDisable( cap );
        break;
    }
    default: break;   // not used by anything visible
    }
}
void gl1_Enable( GLenum c ) { if ( Record( [c] { Able( c, true ); } ) ) Able( c, true ); }
void gl1_Disable( GLenum c ) { if ( Record( [c] { Able( c, false ); } ) ) Able( c, false ); }

// Calls passed through to WebGL, skipped when nothing changes.
#define PASS2( NAME, A, B ) \
    static void Do##NAME( A a, B b ) { static A la; static B lb; static bool set = false; if ( set && la == a && lb == b ) return; Flush(); set = true; la = a; lb = b; gl##NAME( a, b ); } \
    void gl1_##NAME( A a, B b ) { if ( Record( [a, b] { Do##NAME( a, b ); } ) ) Do##NAME( a, b ); }
#define PASS1( NAME, A ) \
    static void Do##NAME( A a ) { static A la; static bool set = false; if ( set && la == a ) return; Flush(); set = true; la = a; gl##NAME( a ); } \
    void gl1_##NAME( A a ) { if ( Record( [a] { Do##NAME( a ); } ) ) Do##NAME( a ); }
PASS2( BlendFunc, GLenum, GLenum )
PASS2( PolygonOffset, GLfloat, GLfloat )
PASS1( DepthFunc, GLenum )
PASS1( DepthMask, GLboolean )
PASS1( FrontFace, GLenum )

void gl1_AlphaFunc( GLenum, GLfloat ref ) { if ( Record( [ref] { Set( st.alphaRef, ref ); } ) ) Set( st.alphaRef, ref ); }   // always GL_GREATER
void gl1_ShadeModel( GLenum ) {}
void gl1_Hint( GLenum, GLenum ) {}
void gl1_Fogi( GLenum, GLint ) {}   // always GL_EXP
void gl1_Fogf( GLenum p, GLfloat v ) { if ( p == GL_FOG_DENSITY ) Set( st.fogDensity, v ); }
void gl1_Fogfv( GLenum p, const GLfloat * v ) { if ( p == GL_FOG_COLOR ) SetArray( st.fogColor, v, 3 ); }
void gl1_TexGeni( GLenum, GLenum, GLint ) {}
void gl1_TexGenfv( GLenum, GLenum, const GLfloat * ) {}
void gl1_Lightfv( GLenum light, GLenum p, const GLfloat * v )
{
    int i = light - GL_LIGHT0;
    if ( i < 0 || i > 1 )
        return;
    if ( p == GL_DIFFUSE ) SetArray( st.lightDiffuse[i], v, 4 );
    if ( p == GL_SPECULAR ) SetArray( st.lightSpecular[i], v, 4 );
    if ( p == GL_POSITION )   // fixed in eye space by the matrix of the moment
    {
        float e[4];
        for ( int r = 0; r < 4; r++ )
            e[r] = st.mv.m[r] * v[0] + st.mv.m[4 + r] * v[1] + st.mv.m[8 + r] * v[2] + st.mv.m[12 + r] * v[3];
        SetArray( st.lightPos[i], e, 4 );
    }
}
void gl1_Materialfv( GLenum, GLenum p, const GLfloat * v )
{
    if ( p == GL_DIFFUSE ) SetArray( st.matDiffuse, v, 4 );
    if ( p == GL_SPECULAR ) SetArray( st.matSpecular, v, 4 );
}

void gl1_Viewport( GLint x, GLint y, GLsizei w, GLsizei h ) { Flush(); glViewport( x, y, w, h ); }
void gl1_ClearColor( GLfloat r, GLfloat g, GLfloat b, GLfloat a ) { glClearColor( r, g, b, a ); }
void gl1_Clear( GLbitfield m ) { Flush(); glClear( m ); }
void gl1_Flush() { Flush(); }
void gl1_Finish() { Flush(); }
GLenum gl1_GetError() { return glGetError(); }
const GLubyte * gl1_GetString( GLenum s ) { return s == GL_EXTENSIONS ? (const GLubyte *)"" : glGetString( s ); }
void gl1_GetFloatv( GLenum p, GLfloat * v )
{
    if ( p == GL_MODELVIEW_MATRIX ) memcpy( v, st.mv.m, sizeof st.mv.m );
    if ( p == GL_PROJECTION_MATRIX ) memcpy( v, st.proj.m, sizeof st.proj.m );
}
void gl1_ReadPixels( GLint x, GLint y, GLsizei w, GLsizei h, GLenum, GLenum, void * out )   // GL_RGB bytes, rows padded to 4
{
    Flush();
    std::vector< GLubyte > rgba( (size_t)w * h * 4 );
    glReadPixels( x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data() );
    size_t pitch = ( w * 3 + 3 ) & ~3;
    for ( int r = 0; r < h; r++ )
        for ( int c = 0; c < w; c++ )
            memcpy( static_cast< GLubyte * >( out ) + r * pitch + c * 3, &rgba[( (size_t)r * w + c ) * 4], 3 );
}

// ---------------------------------------------------------- Textures

void gl1_GenTextures( GLsizei n, GLuint * t ) { glGenTextures( n, t ); }
void gl1_DeleteTextures( GLsizei n, const GLuint * t )
{
    Flush();
    for ( int i = 0; i < n; i++ )
        if ( st.texture == t[i] )
            st.texture = 0;
    glDeleteTextures( n, t );
    sentValid = false;
}
void gl1_BindTexture( GLenum, GLuint t ) { if ( Record( [t] { Set( st.texture, t ); } ) ) Set( st.texture, t ); }
static void BindNow() { Flush(); glBindTexture( GL_TEXTURE_2D, st.texture ); sent.texture = st.texture; }
void gl1_TexParameteri( GLenum target, GLenum p, GLint v ) { BindNow(); glTexParameteri( target, p, v ); }
int gl1_Build2DMipmaps( GLenum target, GLint internal, GLsizei w, GLsizei h, GLenum format, GLenum, const void * pixels )
{
    const int bpp = format == GL_RGBA ? 4 : format == GL_RGB ? 3 : format == GL_LUMINANCE ? 1 : 2;
    const bool alpha = internal == GL_RGBA8 || internal == GL_RGBA4;
    const size_t pitch = ( w * bpp + 3 ) & ~3;
    std::vector< GLubyte > rgba( (size_t)w * h * 4 );
    GLubyte * o = rgba.data();
    for ( int y = 0; y < h; y++ )
    {
        const GLubyte * p = static_cast< const GLubyte * >( pixels ) + y * pitch;
        for ( int x = 0; x < w; x++, p += bpp, o += 4 )
        {
            o[0] = p[0];
            o[1] = bpp > 2 ? p[1] : p[0];
            o[2] = bpp > 2 ? p[2] : p[0];
            o[3] = !alpha ? 255 : bpp == 4 ? p[3] : bpp == 2 ? p[1] : 255;
        }
    }
    BindNow();
    glTexImage2D( target, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data() );
    glGenerateMipmap( target );
    if ( anisotropy > 1 )
        glTexParameterf( target, 0x84FE, anisotropy );
    return 0;
}

// ------------------------------------------------ Display list calls

GLuint gl1_GenLists( GLsizei n ) { GLuint r = nextList; nextList += n; return r; }
void gl1_DeleteLists( GLuint l, GLsizei n ) { while ( n-- ) lists.erase( l++ ); }
void gl1_NewList( GLuint l, GLenum mode )
{
    lists[l].clear();
    recording = l;
    executeToo = mode == GL_COMPILE_AND_EXECUTE;
}
void gl1_EndList() { recording = 0; }
static void Call( GLuint l )
{
    auto it = lists.find( l );
    if ( it != lists.end() )
        for ( auto & f : it->second )
            f();
}
void gl1_CallList( GLuint l ) { if ( Record( [l] { Call( l ); } ) ) Call( l ); }

// ---------------------------------------------------- Vertex arrays

struct Array { bool on = false; int size = 0, stride = 0; const char * data = 0; };
struct Arrays { Array vertex, normal, color, tex; };
static Arrays arrays;
static std::vector< Arrays > savedArrays;
static void ArrayOn( GLenum a, bool on )
{
    ( a == GL_VERTEX_ARRAY ? arrays.vertex : a == GL_NORMAL_ARRAY ? arrays.normal : a == GL_COLOR_ARRAY ? arrays.color : arrays.tex ).on = on;
}
void gl1_EnableClientState( GLenum a ) { ArrayOn( a, true ); }
void gl1_DisableClientState( GLenum a ) { ArrayOn( a, false ); }
void gl1_PushClientAttrib( GLbitfield ) { savedArrays.push_back( arrays ); }
void gl1_PopClientAttrib() { if ( !savedArrays.empty() ) { arrays = savedArrays.back(); savedArrays.pop_back(); } }
static void Point( Array & a, int size, int stride, const void * p )   // always floats
{
    a.size = size;
    a.stride = stride ? stride : size * (int)sizeof( float );
    a.data = static_cast< const char * >( p );
}
void gl1_VertexPointer( GLint s, GLenum, GLsizei st, const void * p ) { Point( arrays.vertex, s, st, p ); }
void gl1_NormalPointer( GLenum, GLsizei st, const void * p ) { Point( arrays.normal, 3, st, p ); }
void gl1_ColorPointer( GLint s, GLenum, GLsizei st, const void * p ) { Point( arrays.color, s, st, p ); }
void gl1_TexCoordPointer( GLint s, GLenum, GLsizei st, const void * p ) { Point( arrays.tex, s, st, p ); }

static Vertex Fetch( unsigned i )
{
    Vertex v = cur;
    auto at = [i]( const Array & a ) { return reinterpret_cast< const float * >( a.data + (size_t)i * a.stride ); };
    const float * p = at( arrays.vertex );
    v.pos[0] = p[0];
    v.pos[1] = p[1];
    v.pos[2] = arrays.vertex.size > 2 ? p[2] : 0;
    v.pos[3] = arrays.vertex.size > 3 ? p[3] : 1;
    if ( arrays.normal.on ) memcpy( v.normal, at( arrays.normal ), 12 );
    if ( arrays.tex.on ) { p = at( arrays.tex ); v.tex[0] = p[0]; v.tex[1] = p[1]; v.tex[2] = 1; }
    if ( arrays.color.on ) { p = at( arrays.color ); for ( int k = 0; k < 4; k++ ) v.color[k] = k < arrays.color.size ? Byte( p[k] ) : 255; }
    return v;
}
void gl1_DrawArrays( GLenum mode, GLint first, GLsizei n )
{
    std::vector< Vertex > v;
    v.reserve( n );
    for ( int i = 0; i < n; i++ )
        v.push_back( Fetch( first + i ) );
    Submit( mode, v );
}
void gl1_DrawElements( GLenum mode, GLsizei n, GLenum, const void * idx )   // always unsigned int
{
    std::vector< Vertex > v;
    v.reserve( n );
    for ( int i = 0; i < n; i++ )
        v.push_back( Fetch( static_cast< const unsigned * >( idx )[i] ) );
    Submit( mode, v );
}
