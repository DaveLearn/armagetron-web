// OpenGL 1.x as the game uses it, implemented on WebGL 2 in ../gl1.cpp.
// The gl* names are macros so they can't clash with the real WebGL ones.
#ifndef AA_WEB_OPENGL_H
#define AA_WEB_OPENGL_H
typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef float GLfloat;
typedef unsigned char GLubyte, GLboolean;

#define GL_FALSE 0x0
#define GL_TRUE 0x1
#define GL_ZERO 0x0
#define GL_ONE 0x1
#define GL_NO_ERROR 0x0
#define GL_POINTS 0x0
#define GL_LINES 0x1
#define GL_LINE_LOOP 0x2
#define GL_LINE_STRIP 0x3
#define GL_TRIANGLES 0x4
#define GL_TRIANGLE_STRIP 0x5
#define GL_TRIANGLE_FAN 0x6
#define GL_QUADS 0x7
#define GL_QUAD_STRIP 0x8
#define GL_LESS 0x201
#define GL_LEQUAL 0x203
#define GL_GREATER 0x204
#define GL_ALWAYS 0x207
#define GL_SRC_ALPHA 0x302
#define GL_ONE_MINUS_SRC_ALPHA 0x303
#define GL_FRONT_AND_BACK 0x408
#define GL_EXP 0x800
#define GL_CW 0x900
#define GL_CCW 0x901
#define GL_CULL_FACE 0xB44
#define GL_LIGHTING 0xB50
#define GL_FOG 0xB60
#define GL_FOG_DENSITY 0xB62
#define GL_FOG_MODE 0xB65
#define GL_FOG_COLOR 0xB66
#define GL_DEPTH_TEST 0xB71
#define GL_MODELVIEW_MATRIX 0xBA6
#define GL_PROJECTION_MATRIX 0xBA7
#define GL_ALPHA_TEST 0xBC0
#define GL_DITHER 0xBD0
#define GL_BLEND 0xBE2
#define GL_PERSPECTIVE_CORRECTION_HINT 0xC50
#define GL_TEXTURE_GEN_S 0xC60
#define GL_TEXTURE_GEN_T 0xC61
#define GL_TEXTURE_GEN_R 0xC62
#define GL_TEXTURE_GEN_Q 0xC63
#define GL_TEXTURE_2D 0xDE1
#define GL_FASTEST 0x1101
#define GL_POSITION 0x1203
#define GL_DIFFUSE 0x1201
#define GL_SPECULAR 0x1202
#define GL_COMPILE 0x1300
#define GL_COMPILE_AND_EXECUTE 0x1301
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_MODELVIEW 0x1700
#define GL_PROJECTION 0x1701
#define GL_TEXTURE 0x1702
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_LUMINANCE 0x1909
#define GL_FLAT 0x1D00
#define GL_SMOOTH 0x1D01
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03
#define GL_S 0x2000
#define GL_T 0x2001
#define GL_R 0x2002
#define GL_Q 0x2003
#define GL_TEXTURE_GEN_MODE 0x2500
#define GL_OBJECT_LINEAR 0x2401
#define GL_OBJECT_PLANE 0x2501
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_LINEAR_MIPMAP_NEAREST 0x2701
#define GL_NEAREST_MIPMAP_LINEAR 0x2702
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_POLYGON_OFFSET_POINT 0x2A01
#define GL_POLYGON_OFFSET_LINE 0x2A02
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_LIGHT0 0x4000
#define GL_LIGHT1 0x4001
#define GL_RGB5 0x8050
#define GL_RGB8 0x8051
#define GL_RGBA4 0x8056
#define GL_RGBA8 0x8058
#define GL_LUMINANCE8_ALPHA8 0x8045
#define GL_VERTEX_ARRAY 0x8074
#define GL_NORMAL_ARRAY 0x8075
#define GL_COLOR_ARRAY 0x8076
#define GL_TEXTURE_COORD_ARRAY 0x8078
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_CLIENT_VERTEX_ARRAY_BIT 0x2

void gl1_Begin(GLenum);
#define glBegin gl1_Begin
void gl1_End();
#define glEnd gl1_End
void gl1_Vertex2f(GLfloat,GLfloat);
#define glVertex2f gl1_Vertex2f
void gl1_Vertex3f(GLfloat,GLfloat,GLfloat);
#define glVertex3f gl1_Vertex3f
void gl1_Vertex3fv(const GLfloat*);
#define glVertex3fv gl1_Vertex3fv
void gl1_Vertex4f(GLfloat,GLfloat,GLfloat,GLfloat);
#define glVertex4f gl1_Vertex4f
void gl1_TexCoord2f(GLfloat,GLfloat);
#define glTexCoord2f gl1_TexCoord2f
void gl1_TexCoord2d(double,double);
#define glTexCoord2d gl1_TexCoord2d
void gl1_TexCoord3f(GLfloat,GLfloat,GLfloat);
#define glTexCoord3f gl1_TexCoord3f
void gl1_TexCoord3fv(const GLfloat*);
#define glTexCoord3fv gl1_TexCoord3fv
void gl1_TexCoord4f(GLfloat,GLfloat,GLfloat,GLfloat);
#define glTexCoord4f gl1_TexCoord4f
void gl1_Color3f(GLfloat,GLfloat,GLfloat);
#define glColor3f gl1_Color3f
void gl1_Color3fv(const GLfloat*);
#define glColor3fv gl1_Color3fv
void gl1_Color4f(GLfloat,GLfloat,GLfloat,GLfloat);
#define glColor4f gl1_Color4f
void gl1_Color4fv(const GLfloat*);
#define glColor4fv gl1_Color4fv
void gl1_Normal3f(GLfloat,GLfloat,GLfloat);
#define glNormal3f gl1_Normal3f
void gl1_Normal3fv(const GLfloat*);
#define glNormal3fv gl1_Normal3fv
void gl1_Rectf(GLfloat,GLfloat,GLfloat,GLfloat);
#define glRectf gl1_Rectf
void gl1_MatrixMode(GLenum);
#define glMatrixMode gl1_MatrixMode
void gl1_LoadIdentity();
#define glLoadIdentity gl1_LoadIdentity
void gl1_LoadMatrixf(const GLfloat*);
#define glLoadMatrixf gl1_LoadMatrixf
void gl1_MultMatrixf(const GLfloat*);
#define glMultMatrixf gl1_MultMatrixf
void gl1_MultMatrixd(const double*);
#define glMultMatrixd gl1_MultMatrixd
void gl1_PushMatrix();
#define glPushMatrix gl1_PushMatrix
void gl1_PopMatrix();
#define glPopMatrix gl1_PopMatrix
void gl1_Translatef(GLfloat,GLfloat,GLfloat);
#define glTranslatef gl1_Translatef
void gl1_Scalef(GLfloat,GLfloat,GLfloat);
#define glScalef gl1_Scalef
void gl1_Rotatef(GLfloat,GLfloat,GLfloat,GLfloat);
#define glRotatef gl1_Rotatef
void gl1_Ortho(double,double,double,double,double,double);
#define glOrtho gl1_Ortho
void gl1_Frustum(double,double,double,double,double,double);
#define glFrustum gl1_Frustum
void gl1_Enable(GLenum);
#define glEnable gl1_Enable
void gl1_Disable(GLenum);
#define glDisable gl1_Disable
void gl1_AlphaFunc(GLenum,GLfloat);
#define glAlphaFunc gl1_AlphaFunc
void gl1_BlendFunc(GLenum,GLenum);
#define glBlendFunc gl1_BlendFunc
void gl1_DepthFunc(GLenum);
#define glDepthFunc gl1_DepthFunc
void gl1_DepthMask(GLboolean);
#define glDepthMask gl1_DepthMask
void gl1_FrontFace(GLenum);
#define glFrontFace gl1_FrontFace
void gl1_PolygonOffset(GLfloat,GLfloat);
#define glPolygonOffset gl1_PolygonOffset
void gl1_ShadeModel(GLenum);
#define glShadeModel gl1_ShadeModel
void gl1_Hint(GLenum,GLenum);
#define glHint gl1_Hint
void gl1_Fogi(GLenum,GLint);
#define glFogi gl1_Fogi
void gl1_Fogf(GLenum,GLfloat);
#define glFogf gl1_Fogf
void gl1_Fogfv(GLenum,const GLfloat*);
#define glFogfv gl1_Fogfv
void gl1_Lightfv(GLenum,GLenum,const GLfloat*);
#define glLightfv gl1_Lightfv
void gl1_Materialfv(GLenum,GLenum,const GLfloat*);
#define glMaterialfv gl1_Materialfv
void gl1_TexGeni(GLenum,GLenum,GLint);
#define glTexGeni gl1_TexGeni
void gl1_TexGenfv(GLenum,GLenum,const GLfloat*);
#define glTexGenfv gl1_TexGenfv
void gl1_Viewport(GLint,GLint,GLsizei,GLsizei);
#define glViewport gl1_Viewport
void gl1_ClearColor(GLfloat,GLfloat,GLfloat,GLfloat);
#define glClearColor gl1_ClearColor
void gl1_Clear(GLbitfield);
#define glClear gl1_Clear
void gl1_Flush();
#define glFlush gl1_Flush
void gl1_Finish();
#define glFinish gl1_Finish
GLenum gl1_GetError();
#define glGetError gl1_GetError
const GLubyte* gl1_GetString(GLenum);
#define glGetString gl1_GetString
void gl1_GetFloatv(GLenum,GLfloat*);
#define glGetFloatv gl1_GetFloatv
void gl1_ReadPixels(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*);
#define glReadPixels gl1_ReadPixels
void gl1_GenTextures(GLsizei,GLuint*);
#define glGenTextures gl1_GenTextures
void gl1_DeleteTextures(GLsizei,const GLuint*);
#define glDeleteTextures gl1_DeleteTextures
void gl1_BindTexture(GLenum,GLuint);
#define glBindTexture gl1_BindTexture
void gl1_TexParameteri(GLenum,GLenum,GLint);
#define glTexParameteri gl1_TexParameteri
GLuint gl1_GenLists(GLsizei);
#define glGenLists gl1_GenLists
void gl1_DeleteLists(GLuint,GLsizei);
#define glDeleteLists gl1_DeleteLists
void gl1_NewList(GLuint,GLenum);
#define glNewList gl1_NewList
void gl1_EndList();
#define glEndList gl1_EndList
void gl1_CallList(GLuint);
#define glCallList gl1_CallList
void gl1_EnableClientState(GLenum);
#define glEnableClientState gl1_EnableClientState
void gl1_DisableClientState(GLenum);
#define glDisableClientState gl1_DisableClientState
void gl1_PushClientAttrib(GLbitfield);
#define glPushClientAttrib gl1_PushClientAttrib
void gl1_PopClientAttrib();
#define glPopClientAttrib gl1_PopClientAttrib
void gl1_VertexPointer(GLint,GLenum,GLsizei,const void*);
#define glVertexPointer gl1_VertexPointer
void gl1_NormalPointer(GLenum,GLsizei,const void*);
#define glNormalPointer gl1_NormalPointer
void gl1_ColorPointer(GLint,GLenum,GLsizei,const void*);
#define glColorPointer gl1_ColorPointer
void gl1_TexCoordPointer(GLint,GLenum,GLsizei,const void*);
#define glTexCoordPointer gl1_TexCoordPointer
void gl1_DrawArrays(GLenum,GLint,GLsizei);
#define glDrawArrays gl1_DrawArrays
void gl1_DrawElements(GLenum,GLsizei,GLenum,const void*);
#define glDrawElements gl1_DrawElements

int gl1_Build2DMipmaps(GLenum target, GLint internal, GLsizei w, GLsizei h, GLenum format, GLenum type, const void* pixels);
#define gluBuild2DMipmaps gl1_Build2DMipmaps
void gl1_LookAt(double ex,double ey,double ez,double cx,double cy,double cz,double ux,double uy,double uz);
#define gluLookAt gl1_LookAt
static inline const GLubyte* gluErrorString(GLenum) { return (const GLubyte*)"WebGL error"; }

// Called by the window layer.
void gl1_Init();
void gl1_EndFrame();
#endif
