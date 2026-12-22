/* GL headers per platform: GLES2 on the TVs, the legacy OpenGL 2.1 profile on the Mac preview
   (it still takes GLSL 1.20 with the GLES2 subset the shaders use). */
#ifndef SB_GL_H
#define SB_GL_H
#if defined(SB_MAC)
#  define GL_SILENCE_DEPRECATION 1
#  if defined(SB_WIN)
#    include "platform/win/win_gl.h"
#  elif defined(SB_LINUX)
#    define GL_GLEXT_PROTOTYPES 1
#    include <GL/gl.h>
#    include <GL/glext.h>
#  else
#    include <OpenGL/gl.h>
#  endif
#  define SB_GLSL_PRECISION ""
#else
#  include <GLES2/gl2.h>
#  define SB_GLSL_PRECISION "precision mediump float;\n"
#endif
#endif
