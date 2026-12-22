/* Windows' own opengl32 stops at OpenGL 1.1: everything newer the app draws with is asked of the driver once the context
   exists (win_gl_load, platform/win/plat_win.c). */
#ifndef SB_WIN_GL_H
#define SB_WIN_GL_H
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_opengl_glext.h>
#define SB_GL_LIST(X) \
  X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) X(PFNGLBINDBUFFERPROC, glBindBuffer) \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) X(PFNGLBUFFERDATAPROC, glBufferData) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
  X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLCREATESHADERPROC, glCreateShader) \
  X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation) \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM1IPROC, glUniform1i) \
  X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
  X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)
#define SB_GL_NAMES 1
#define glActiveTexture sb_glActiveTexture
#define glAttachShader sb_glAttachShader
#define glBindAttribLocation sb_glBindAttribLocation
#define glBindBuffer sb_glBindBuffer
#define glBindFramebuffer sb_glBindFramebuffer
#define glBlendFuncSeparate sb_glBlendFuncSeparate
#define glBufferData sb_glBufferData
#define glBufferSubData sb_glBufferSubData
#define glCheckFramebufferStatus sb_glCheckFramebufferStatus
#define glCompileShader sb_glCompileShader
#define glCreateProgram sb_glCreateProgram
#define glCreateShader sb_glCreateShader
#define glDeleteFramebuffers sb_glDeleteFramebuffers
#define glDisableVertexAttribArray sb_glDisableVertexAttribArray
#define glEnableVertexAttribArray sb_glEnableVertexAttribArray
#define glFramebufferTexture2D sb_glFramebufferTexture2D
#define glGenBuffers sb_glGenBuffers
#define glGenFramebuffers sb_glGenFramebuffers
#define glGetAttribLocation sb_glGetAttribLocation
#define glGetProgramInfoLog sb_glGetProgramInfoLog
#define glGetProgramiv sb_glGetProgramiv
#define glGetShaderInfoLog sb_glGetShaderInfoLog
#define glGetShaderiv sb_glGetShaderiv
#define glGetUniformLocation sb_glGetUniformLocation
#define glLinkProgram sb_glLinkProgram
#define glShaderSource sb_glShaderSource
#define glUniform1f sb_glUniform1f
#define glUniform1i sb_glUniform1i
#define glUniform2f sb_glUniform2f
#define glUniform4f sb_glUniform4f
#define glUseProgram sb_glUseProgram
#define glVertexAttribPointer sb_glVertexAttribPointer
#define glBlitFramebuffer sb_glBlitFramebuffer
#ifndef SB_GL_DEFINE
#define X(T, n) extern T n;
SB_GL_LIST(X)
#undef X
#endif
#endif
