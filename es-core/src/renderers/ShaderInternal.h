#pragma once

#include "Shader.h"

namespace Renderer
{
	extern std::string SHADER_VERSION_STRING;
}

#if defined(NDEBUG)
#define SHADER_GL_CALL(Function) (Function)
#else
#define SHADER_GL_CALL(Function) GL_CHECK_ERROR(Function)
#endif
