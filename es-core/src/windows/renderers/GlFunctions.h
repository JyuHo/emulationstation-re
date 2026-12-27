#pragma once
#ifndef ES_CORE_WINDOWS_GL_FUNCTIONS_H
#define ES_CORE_WINDOWS_GL_FUNCTIONS_H

// Windows only links the functions of OpenGL 1.1: the graphics driver gives the others, once there
// is a context. They have the same names here, so that the renderer does not know. Included by
// GlHeaders.h.

#define ES_GL_FUNCTIONS(X)                                         \
	X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                     \
	X(PFNGLATTACHSHADERPROC, glAttachShader)                       \
	X(PFNGLBINDBUFFERPROC, glBindBuffer)                           \
	X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                 \
	X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                 \
	X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate)             \
	X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer)                 \
	X(PFNGLBUFFERDATAPROC, glBufferData)                           \
	X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)                     \
	X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)   \
	X(PFNGLCLIENTWAITSYNCPROC, glClientWaitSync)                   \
	X(PFNGLCOMPILESHADERPROC, glCompileShader)                     \
	X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                     \
	X(PFNGLCREATESHADERPROC, glCreateShader)                       \
	X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                     \
	X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)           \
	X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                     \
	X(PFNGLDELETESHADERPROC, glDeleteShader)                       \
	X(PFNGLDELETESYNCPROC, glDeleteSync)                           \
	X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)           \
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
	X(PFNGLFENCESYNCPROC, glFenceSync)                             \
	X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)       \
	X(PFNGLGENBUFFERSPROC, glGenBuffers)                           \
	X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                 \
	X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                 \
	X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap)                   \
	X(PFNGLGETACTIVEUNIFORMPROC, glGetActiveUniform)               \
	X(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation)             \
	X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)             \
	X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                       \
	X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)               \
	X(PFNGLGETSHADERIVPROC, glGetShaderiv)                         \
	X(PFNGLGETSTRINGIPROC, glGetStringi)                           \
	X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)           \
	X(PFNGLLINKPROGRAMPROC, glLinkProgram)                         \
	X(PFNGLMAPBUFFERRANGEPROC, glMapBufferRange)                   \
	X(PFNGLSHADERSOURCEPROC, glShaderSource)                       \
	X(PFNGLUNIFORM1FPROC, glUniform1f)                             \
	X(PFNGLUNIFORM1IPROC, glUniform1i)                             \
	X(PFNGLUNIFORM2FPROC, glUniform2f)                             \
	X(PFNGLUNIFORM4FPROC, glUniform4f)                             \
	X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)               \
	X(PFNGLUNMAPBUFFERPROC, glUnmapBuffer)                         \
	X(PFNGLUSEPROGRAMPROC, glUseProgram)                           \
	X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

// Newer than OpenGL 3.3: replaced when the driver does not have them
#define ES_GL_OPTIONAL_FUNCTIONS(X)                            \
	X(PFNGLINVALIDATEFRAMEBUFFERPROC, glInvalidateFramebuffer) \
	X(PFNGLTEXSTORAGE2DPROC, glTexStorage2D)

#define ES_GL_DECLARE(type, name) extern type name;
ES_GL_FUNCTIONS(ES_GL_DECLARE)
ES_GL_OPTIONAL_FUNCTIONS(ES_GL_DECLARE)
#undef ES_GL_DECLARE

namespace Renderer
{
	// With a context. False when a function is missing
	bool loadGlFunctions();
}   // namespace Renderer

#endif   // ES_CORE_WINDOWS_GL_FUNCTIONS_H
