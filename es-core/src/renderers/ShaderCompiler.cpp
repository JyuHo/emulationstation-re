#include "Shader.h"
#include "ShaderInternal.h"
#include "Log.h"
#include "resources/ResourceManager.h"

#include <cstring>

namespace Renderer
{
	static std::string appendVersionAndType(const std::string& shaderCode, const std::string& customDefines, const std::string& defaultVersion)
	{
		auto pos = shaderCode.find("#version");
		if (pos != std::string::npos)
		{
			auto next = shaderCode.find('\n', pos);
			if (next != std::string::npos && next + 1 < shaderCode.length())
				return shaderCode.substr(0, next + 1) + customDefines + "\n" + shaderCode.substr(next + 1);
		}

		return defaultVersion + customDefines + "\n" + shaderCode;
	}

	bool ShaderProgram::loadFromFile(const std::string& path)
	{
		if (!ResourceManager::getInstance()->fileExists(path))
			return false;

		// This will load the entire GLSL source code into the string variable.
		const ResourceData& shaderData = ResourceManager::getInstance()->getFileData(path);

		std::string shaderCode;
		shaderCode.assign(reinterpret_cast<const char*>(shaderData.ptr.get()), shaderData.length);

		Shader vertex = Shader::createShader(GL_VERTEX_SHADER, appendVersionAndType(shaderCode, "#define VERTEX", SHADER_VERSION_STRING));
		Shader fragment;
		if (vertex.compileStatus)
			fragment = Shader::createShader(GL_FRAGMENT_SHADER, appendVersionAndType(shaderCode, "#define FRAGMENT", SHADER_VERSION_STRING));

		// Theme shaders written for GLES2 often omit #version. Prefer native GLSL ES
		// 3.00, but retain compatibility with those shaders when they use legacy syntax.
		if ((!vertex.compileStatus || !fragment.compileStatus) && shaderCode.find("#version") == std::string::npos)
		{
			vertex.deleteShader();
			fragment.deleteShader();
			LOG(LogWarning) << "Retrying legacy GLSL ES 1.00 shader under OpenGL ES 3.0: " << path;
			const std::string legacyVersion = "#version 100\n";
			vertex = Shader::createShader(GL_VERTEX_SHADER, appendVersionAndType(shaderCode, "#define VERTEX", legacyVersion));
			if (vertex.compileStatus)
				fragment = Shader::createShader(GL_FRAGMENT_SHADER, appendVersionAndType(shaderCode, "#define FRAGMENT", legacyVersion));
		}

		if (!vertex.compileStatus)
		{
			LOG(LogError) << "Failed to compile GLSL VERTEX shader : " << path;
			return false;
		}

		if (!fragment.compileStatus)
		{
			vertex.deleteShader();
			LOG(LogError) << "Failed to compile GLSL FRAGMENT shader : " << path;
			return false;
		}

		return createShaderProgram(vertex, fragment);
	}

	bool ShaderProgram::createShaderProgram(Shader& vertexShader, Shader& fragmentShader)
	{
		GLuint programId = glCreateProgram();

		SHADER_GL_CALL(glAttachShader(programId, vertexShader.id));
		SHADER_GL_CALL(glAttachShader(programId, fragmentShader.id));

		SHADER_GL_CALL(glLinkProgram(programId));

		GLint isCompiled = GL_FALSE;
		GLint maxLength = 0;

		SHADER_GL_CALL(glGetProgramiv(programId, GL_LINK_STATUS, &isCompiled));
		SHADER_GL_CALL(glGetProgramiv(programId, GL_INFO_LOG_LENGTH, &maxLength));

		if (maxLength > 1)
		{
			char* infoLog = new char[maxLength + 1];

			SHADER_GL_CALL(glGetProgramInfoLog(programId, maxLength, &maxLength, infoLog));

			if (isCompiled == GL_FALSE)
				LOG(LogError) << "GLSL Link (Texture) Error\n"
				              << infoLog;
			else
			{
				if (strstr(infoLog, "WARNING") || strstr(infoLog, "warning") || strstr(infoLog, "Warning"))
					LOG(LogWarning) << "GLSL Link (Texture) Warning\n"
					                << infoLog;
				else
					LOG(LogInfo) << "GLSL Link (Texture) Message\n"
					             << infoLog;
			}

			delete[] infoLog;
		}

		this->linkStatus = isCompiled;
		if (this->linkStatus != GL_TRUE)
		{
			// Nothing refers to them: release the program and both shaders now
			SHADER_GL_CALL(glDeleteProgram(programId));
			vertexShader.deleteShader();
			fragmentShader.deleteShader();
			return false;
		}

		mAttachedShaders.push_back(vertexShader);
		mAttachedShaders.push_back(fragmentShader);

		this->mId = programId;
		findAttribsAndUniforms();
		return true;
	}
}   // namespace Renderer
