// OpenGL: vitaGL en la consola; en PC, el del sistema, pidiendo las funciones modernas a SDL.
#pragma once
#ifdef VITA
#include <vitaGL.h>
#else
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#define FUNCIONES_GL(X) X(ACTIVETEXTURE, glActiveTexture) X(CREATESHADER, glCreateShader) X(SHADERSOURCE, glShaderSource) X(COMPILESHADER, glCompileShader) X(GETSHADERIV, glGetShaderiv) \
    X(GETSHADERINFOLOG, glGetShaderInfoLog) X(CREATEPROGRAM, glCreateProgram) X(ATTACHSHADER, glAttachShader) X(BINDATTRIBLOCATION, glBindAttribLocation) X(LINKPROGRAM, glLinkProgram) \
    X(GETPROGRAMIV, glGetProgramiv) X(USEPROGRAM, glUseProgram) X(GETUNIFORMLOCATION, glGetUniformLocation) X(UNIFORM1I, glUniform1i) X(UNIFORM4FV, glUniform4fv) X(GENFRAMEBUFFERS, glGenFramebuffers) \
    X(BINDFRAMEBUFFER, glBindFramebuffer) X(FRAMEBUFFERTEXTURE2D, glFramebufferTexture2D) X(CHECKFRAMEBUFFERSTATUS, glCheckFramebufferStatus) X(BLITFRAMEBUFFER, glBlitFramebuffer) \
    X(BLENDFUNCSEPARATE, glBlendFuncSeparate) X(BLENDEQUATIONSEPARATE, glBlendEquationSeparate) X(VERTEXATTRIBPOINTER, glVertexAttribPointer) X(ENABLEVERTEXATTRIBARRAY, glEnableVertexAttribArray)
#define X(M, f) extern PFN##GL##M##PROC p_##f;
FUNCIONES_GL(X)
#undef X
#define glActiveTexture p_glActiveTexture
#define glCreateShader p_glCreateShader
#define glShaderSource p_glShaderSource
#define glCompileShader p_glCompileShader
#define glGetShaderiv p_glGetShaderiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glCreateProgram p_glCreateProgram
#define glAttachShader p_glAttachShader
#define glBindAttribLocation p_glBindAttribLocation
#define glLinkProgram p_glLinkProgram
#define glGetProgramiv p_glGetProgramiv
#define glUseProgram p_glUseProgram
#define glGetUniformLocation p_glGetUniformLocation
#define glUniform1i p_glUniform1i
#define glUniform4fv p_glUniform4fv
#define glGenFramebuffers p_glGenFramebuffers
#define glBindFramebuffer p_glBindFramebuffer
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glBlitFramebuffer p_glBlitFramebuffer
#define glBlendFuncSeparate p_glBlendFuncSeparate
#define glBlendEquationSeparate p_glBlendEquationSeparate
#define glVertexAttribPointer p_glVertexAttribPointer
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#endif
