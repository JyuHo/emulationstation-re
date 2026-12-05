#include "Shader.h"
#include "ShaderInternal.h"
#include "Log.h"

namespace Renderer
{
	std::string SHADER_VERSION_STRING;

	Shader Shader::createShader(GLenum type, const std::string& source)
	{
		const GLuint shaderId = glCreateShader(type);

		Shader ret;
		if (!ret.compile(shaderId, source.c_str(), type))
			glDeleteShader(shaderId);
		return ret;
	}

	void Shader::deleteShader()
	{
		if (id >= 0 && compileStatus)
		{
			glDeleteShader(id);
			compileStatus = false;
			id = -1;
		}
	}

	bool Shader::compile(GLuint id, const char* source, GLenum type)
	{
		// Try to compile GLSL source code
		SHADER_GL_CALL(glShaderSource(id, 1, &source, nullptr));
		SHADER_GL_CALL(glCompileShader(id));

		// Check compile status (ok, warning, error)
		GLint isCompiled = GL_FALSE;
		GLint maxLength = 0;
		SHADER_GL_CALL(glGetShaderiv(id, GL_COMPILE_STATUS, &isCompiled));
		SHADER_GL_CALL(glGetShaderiv(id, GL_INFO_LOG_LENGTH, &maxLength));

		// Read log if any
		if (maxLength > 1)
		{
			char* infoLog = new char[maxLength + 1];

			SHADER_GL_CALL(glGetShaderInfoLog(id, maxLength, &maxLength, infoLog));

			std::string shaderType = (type == GL_FRAGMENT_SHADER) ? "Fragment" : "Vertex";

			if (isCompiled == GL_FALSE)
			{
				LOG(LogError) << "GLSL " << shaderType << " Compile Error\n"
				              << infoLog;
				delete[] infoLog;
				return false;
			}
			else
			{
				if (strstr(infoLog, "WARNING") || strstr(infoLog, "warning") || strstr(infoLog, "Warning"))
					LOG(LogWarning) << "GLSL " << shaderType << " Compile Warning\n"
					                << infoLog;
				else
					LOG(LogInfo) << "GLSL " << shaderType << " Compile Message\n"
					             << infoLog;

				delete[] infoLog;
			}
		}

		// Compile OK ? Affect shader id
		compileStatus = isCompiled;
		if (compileStatus == GL_TRUE)
		{
			this->id = id;
			return true;
		}

		return false;
	}
}   // namespace Renderer
