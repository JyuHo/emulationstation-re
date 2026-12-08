#include "Shader.h"
#include "ShaderInternal.h"

#include <set>

namespace Renderer
{
	// Locations are queried once; builtInUniforms marks the names the shader
	// sets itself so custom uniforms with the same name are not written twice.
	static const std::set<std::string>& builtInUniforms()
	{
		static const std::set<std::string> names = {
			"MVPMatrix",
			"VertexCoord", "positionVertex",
			"TexCoord", "texCoordVertex",
			"COLOR", "colorVertex",
			"TextureSize", "textureSize",
			"OutputSize", "outputSize",
			"OutputOffset", "outputOffset",
			"InputSize", "inputSize",
			"Resolution", "resolution",
			"saturation", "es_cornerRadius",
			"FrameCount", "FrameDirection",
			"u_tex", "textureSampler", "Texture"
		};
		return names;
	}

	void ShaderProgram::findAttribsAndUniforms()
	{
		invalidateUniformCache();

		// Matrix
		mvpUniform = glGetUniformLocation(mId, "MVPMatrix");

		// Attribs
		mPositionAttribute = glGetAttribLocation(mId, "VertexCoord");
		if (mPositionAttribute == -1)
			mPositionAttribute = glGetAttribLocation(mId, "positionVertex");

		mTexCoordAttribute = glGetAttribLocation(mId, "TexCoord");
		if (mTexCoordAttribute == -1)
			mTexCoordAttribute = glGetAttribLocation(mId, "texCoordVertex");

		mColorAttribute = glGetAttribLocation(mId, "COLOR");
		if (mColorAttribute == -1)
			mColorAttribute = glGetAttribLocation(mId, "colorVertex");

		// Uniforms
		mTextureSize = glGetUniformLocation(mId, "TextureSize");
		if (mTextureSize == -1)
			mTextureSize = glGetUniformLocation(mId, "textureSize");

		mOutputSize = glGetUniformLocation(mId, "OutputSize");
		if (mOutputSize == -1)
			mOutputSize = glGetUniformLocation(mId, "outputSize");

		mOutputOffset = glGetUniformLocation(mId, "OutputOffset");
		if (mOutputOffset == -1)
			mOutputOffset = glGetUniformLocation(mId, "outputOffset");

		mInputSize = glGetUniformLocation(mId, "InputSize");
		if (mInputSize == -1)
			mInputSize = glGetUniformLocation(mId, "inputSize");

		mResolution = glGetUniformLocation(mId, "Resolution");
		if (mResolution == -1)
			mResolution = glGetUniformLocation(mId, "resolution");

		mSaturation = glGetUniformLocation(mId, "saturation");
		mCornerRadius = glGetUniformLocation(mId, "es_cornerRadius");

		mSamplerUniform = glGetUniformLocation(mId, "u_tex");
		mSamplerInitialized = false;
		if (mSamplerUniform == -1)
			mSamplerUniform = glGetUniformLocation(mId, "textureSampler");
		if (mSamplerUniform == -1)
			mSamplerUniform = glGetUniformLocation(mId, "Texture");

		mFrameCount = glGetUniformLocation(mId, "FrameCount");
		mFrameDirection = glGetUniformLocation(mId, "FrameDirection");

		GLint numUniforms = 0;
		SHADER_GL_CALL(glGetProgramiv(mId, GL_ACTIVE_UNIFORMS, &numUniforms));

		for (int i = 0; i < numUniforms; ++i)
		{
			GLenum type;
			GLsizei length;
			GLint size;

			char buffer[256];
			SHADER_GL_CALL(glGetActiveUniform(mId, i, (GLsizei)sizeof(buffer), &length, &size, &type, buffer));

			std::string uniformName = buffer;
			if (builtInUniforms().find(uniformName) != builtInUniforms().cend())
				continue;

			UniformInfo info;
			info.location = glGetUniformLocation(mId, uniformName.c_str());
			info.type = type;

			mCustomUniforms[uniformName] = info;
		}
	}

// Skips redundant uniform writes on ES 3.0. Other backends keep the original
// unconditional behaviour.
#define SHADER_UNIFORM_CACHED(field, expression)                           \
	if (mUniformCache.field##Valid && mUniformCache.field == (expression)) \
		return;                                                            \
	mUniformCache.field = (expression);                                    \
	mUniformCache.field##Valid = true;
}   // namespace Renderer
