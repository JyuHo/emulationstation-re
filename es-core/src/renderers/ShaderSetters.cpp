#include "Shader.h"
#include "ShaderInternal.h"
#include "renderers/Renderer.h"

#include <algorithm>
#include <cstring>

namespace Renderer
{
// Each setter writes a cached uniform only when its value changed. The
// matrix is compared byte-wise; the other values use the typed cache.
//
// Skips redundant uniform writes on ES 3.0. Other backends keep the original
// unconditional behaviour.
#define SHADER_UNIFORM_CACHED(field, expression)                           \
	if (mUniformCache.field##Valid && mUniformCache.field == (expression)) \
		return;                                                            \
	mUniformCache.field = (expression);                                    \
	mUniformCache.field##Valid = true;

	void ShaderProgram::setMatrix(const Transform4x4f& mvpMatrix)
	{
		if (mvpUniform == -1 || mvpUniform == GL_INVALID_VALUE || mvpUniform == GL_INVALID_OPERATION)
			return;

		const float* values = (const float*)&mvpMatrix;
		if (mUniformCache.matrixValid && std::equal(values, values + 16, mUniformCache.matrix))
			return;

		memcpy(mUniformCache.matrix, values, sizeof(mUniformCache.matrix));
		mUniformCache.matrixValid = true;

		SHADER_GL_CALL(glUniformMatrix4fv(mvpUniform, 1, GL_FALSE, (const float*)&mvpMatrix));
	}

	void ShaderProgram::setSaturation(GLfloat saturation)
	{
		if (mSaturation == -1)
			return;

		SHADER_UNIFORM_CACHED(saturation, saturation)
		SHADER_GL_CALL(glUniform1f(mSaturation, saturation));
	}

	void ShaderProgram::setCornerRadius(GLfloat radius)
	{
		if (mCornerRadius == -1)
			return;

		SHADER_UNIFORM_CACHED(cornerRadius, radius)
		SHADER_GL_CALL(glUniform1f(mCornerRadius, radius));
	}

	void ShaderProgram::setTextureSize(const Vector2f& size)
	{
		if (mTextureSize == -1)
			return;

		SHADER_UNIFORM_CACHED(textureSize, size)
		SHADER_GL_CALL(glUniform2f(mTextureSize, size.x(), size.y()));
	}

	void ShaderProgram::setInputSize(const Vector2f& size)
	{
		if (mInputSize == -1)
			return;

		SHADER_UNIFORM_CACHED(inputSize, size)
		SHADER_GL_CALL(glUniform2f(mInputSize, size.x(), size.y()));
	}

	void ShaderProgram::setOutputSize(const Vector2f& size)
	{
		if (mOutputSize == -1)
			return;

		SHADER_UNIFORM_CACHED(outputSize, size)
		SHADER_GL_CALL(glUniform2f(mOutputSize, size.x(), size.y()));
	}

	void ShaderProgram::setOutputOffset(const Vector2f& size)
	{
		if (mOutputOffset == -1)
			return;

		SHADER_UNIFORM_CACHED(outputOffset, size)
		SHADER_GL_CALL(glUniform2f(mOutputOffset, size.x(), size.y()));
	}

	void ShaderProgram::setResolution()
	{
		if (mResolution == -1)
			return;

		const Vector2f resolution((float)getScreenWidth(), (float)getScreenHeight());

		SHADER_UNIFORM_CACHED(resolution, resolution)
		SHADER_GL_CALL(glUniform2f(mResolution, resolution.x(), resolution.y()));
	}

	void ShaderProgram::setFrameCount(int frame)
	{
		if (mUniformCache.frameCountValid && mUniformCache.frameCount == frame)
			return;

		mUniformCache.frameCount = frame;
		mUniformCache.frameCountValid = true;

		if (mFrameDirection != -1)
			SHADER_GL_CALL(glUniform1i(mFrameDirection, 1));

		if (mFrameCount != -1)
			SHADER_GL_CALL(glUniform1i(mFrameCount, frame));
	}
}   // namespace Renderer
