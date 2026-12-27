#include "renderers/GlHeaders.h"

#include "Log.h"

#include <SDL3/SDL_video.h>

#include <algorithm>

#define ES_GL_DEFINE(type, name) type name = nullptr;
ES_GL_FUNCTIONS(ES_GL_DEFINE)
ES_GL_OPTIONAL_FUNCTIONS(ES_GL_DEFINE)
#undef ES_GL_DEFINE

namespace
{
	// Only a hint for the driver
	void APIENTRY skipInvalidate(GLenum, GLsizei, const GLenum*) {}

	// The same levels, made one by one
	void APIENTRY makeLevels(GLenum target, GLsizei levels, GLenum format, GLsizei width, GLsizei height)
	{
		for (GLsizei level = 0; level < levels; ++level)
		{
			glTexImage2D(target, level, static_cast<GLint>(format), width, height, 0, format == GL_R8 ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
			width = std::max(width / 2, 1);
			height = std::max(height / 2, 1);
		}
		glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, levels - 1);
	}
}   // namespace

template <typename Function>
static bool load(Function& function, const char* name)
{
	function = reinterpret_cast<Function>(SDL_GL_GetProcAddress(name));
	return function != nullptr;
}

bool Renderer::loadGlFunctions()
{
	bool isComplete = true;
#define ES_GL_LOAD(type, name)                                           \
	if (!load(name, #name))                                              \
	{                                                                    \
		LOG(LogError) << "OpenGL: the graphics driver has no " << #name; \
		isComplete = false;                                              \
	}
	ES_GL_FUNCTIONS(ES_GL_LOAD)
#undef ES_GL_LOAD

	if (!load(glInvalidateFramebuffer, "glInvalidateFramebuffer"))
		glInvalidateFramebuffer = skipInvalidate;
	if (!load(glTexStorage2D, "glTexStorage2D"))
		glTexStorage2D = makeLevels;
	return isComplete;
}
