#include "Shader.h"
#include "ShaderInternal.h"
#include "renderers/Renderer.h"

#include <cstdint>

namespace Renderer
{
	// The program owns its vertex array and the shader objects attached at link
	// time; deleteProgram() releases both before the GL context goes away.
	ShaderProgram::ShaderProgram()
	{
	}

	void ShaderProgram::deleteProgram()
	{
		if (mVertexArray != 0)
		{
			SHADER_GL_CALL(glDeleteVertexArrays(1, &mVertexArray));
			mVertexArray = 0;
		}

		if (mId >= 0)
		{
			for (auto shader : mAttachedShaders)
				shader.deleteShader();

			mAttachedShaders.clear();

			SHADER_GL_CALL(glDeleteProgram(mId));
			mId = -1;
		}
	}

	void ShaderProgram::select(GLuint vertexBuffer, GLuint indexBuffer)
	{
		SHADER_GL_CALL(glUseProgram(mId));

		if (mSamplerUniform != -1 && !mSamplerInitialized)
		{
			SHADER_GL_CALL(glUniform1i(mSamplerUniform, 0));
			mSamplerInitialized = true;
		}

		if (mVertexArray == 0)
		{
			SHADER_GL_CALL(glGenVertexArrays(1, &mVertexArray));
			SHADER_GL_CALL(glBindVertexArray(mVertexArray));
			SHADER_GL_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

			// Element array bindings are vertex array state. Zero when unused.
			SHADER_GL_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer));

			if (mPositionAttribute != -1)
			{
				const void* offset = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(offsetof(GpuVertex, x)));   // NOLINT(performance-no-int-to-ptr)
				SHADER_GL_CALL(glVertexAttribPointer(mPositionAttribute, 2, GL_FLOAT, GL_FALSE, sizeof(GpuVertex), offset));
				SHADER_GL_CALL(glEnableVertexAttribArray(mPositionAttribute));
			}

			if (mColorAttribute != -1)
			{
				const void* offset = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(offsetof(GpuVertex, col)));   // NOLINT(performance-no-int-to-ptr)
				SHADER_GL_CALL(glVertexAttribPointer(mColorAttribute, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(GpuVertex), offset));
				SHADER_GL_CALL(glEnableVertexAttribArray(mColorAttribute));
			}

			if (mTexCoordAttribute != -1)
			{
				const void* offset = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(offsetof(GpuVertex, u)));   // NOLINT(performance-no-int-to-ptr)
				SHADER_GL_CALL(glVertexAttribPointer(mTexCoordAttribute, 2, GL_FLOAT, GL_FALSE, sizeof(GpuVertex), offset));
				SHADER_GL_CALL(glEnableVertexAttribArray(mTexCoordAttribute));
			}
		}
		else
			SHADER_GL_CALL(glBindVertexArray(mVertexArray));
	}

	void ShaderProgram::unSelect()
	{
		SHADER_GL_CALL(glBindVertexArray(0));
		SHADER_GL_CALL(glUseProgram(0));
	}
}   // namespace Renderer
