// Pide a SDL las funciones modernas de OpenGL. Aqui no se usa gl.h: sus nombres cortos taparian los de verdad.
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#define FUNCIONES(X) X(ACTIVETEXTURE, glActiveTexture) X(CREATESHADER, glCreateShader) X(SHADERSOURCE, glShaderSource) X(COMPILESHADER, glCompileShader) X(GETSHADERIV, glGetShaderiv) \
    X(GETSHADERINFOLOG, glGetShaderInfoLog) X(CREATEPROGRAM, glCreateProgram) X(ATTACHSHADER, glAttachShader) X(BINDATTRIBLOCATION, glBindAttribLocation) X(LINKPROGRAM, glLinkProgram) \
    X(GETPROGRAMIV, glGetProgramiv) X(USEPROGRAM, glUseProgram) X(GETUNIFORMLOCATION, glGetUniformLocation) X(UNIFORM1I, glUniform1i) X(UNIFORM4FV, glUniform4fv) X(GENFRAMEBUFFERS, glGenFramebuffers) \
    X(BINDFRAMEBUFFER, glBindFramebuffer) X(FRAMEBUFFERTEXTURE2D, glFramebufferTexture2D) X(CHECKFRAMEBUFFERSTATUS, glCheckFramebufferStatus) X(BLITFRAMEBUFFER, glBlitFramebuffer) \
    X(BLENDFUNCSEPARATE, glBlendFuncSeparate) X(BLENDEQUATIONSEPARATE, glBlendEquationSeparate) X(VERTEXATTRIBPOINTER, glVertexAttribPointer) X(ENABLEVERTEXATTRIBARRAY, glEnableVertexAttribArray)
#define X(M, f) PFN##GL##M##PROC p_##f;
FUNCIONES(X)
#undef X
const char *buscaGL() {  // devuelve el nombre de la que falte
#define X(M, f) p_##f = (PFN##GL##M##PROC)SDL_GL_GetProcAddress(#f); if (!p_##f) return #f;
    FUNCIONES(X)
#undef X
    return nullptr;
}
