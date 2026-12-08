#pragma once
#ifndef ES_CORE_RENDERER_SHADER_H
#define ES_CORE_RENDERER_SHADER_H

#include "GlHeaders.h"
#include "math/Transform4x4f.h"
// Vector2f is held by value in the uniform cache below.
#include "math/Vector2f.h"

#include <string>
#include <vector>
#include <map>

namespace Renderer
{
	class Shader
	{
	  public:
		Shader()
		{
			id = 0;   // GL never names a shader 0
			compileStatus = false;
		}

		static Shader createShader(GLenum type, const std::string& source);
		void deleteShader();

		GLuint id;
		bool compileStatus;

	  private:
		// Compile a shader
		// id should be a valid shader id created by glCreateShader with GL_VERTEX_SHADER or GL_FRAGMENT_SHADER type
		bool compile(GLuint id, const char* source, GLenum type);
	};

	class ShaderProgram
	{
	  public:
		ShaderProgram();

		bool loadFromFile(const std::string& path);

		// Links vertex and fragment shaders together to make a GLSL program
		bool createShaderProgram(Shader& vertexShader, Shader& fragmentShader);

		void select(GLuint vertexBuffer, GLuint indexBuffer);
		void unSelect();

		void setMatrix(const Transform4x4f& mvpMatrix);
		void setSaturation(GLfloat saturation);
		void setTextureSize(const Vector2f& size);
		void setInputSize(const Vector2f& size);
		void setOutputSize(const Vector2f& size);
		void setOutputOffset(const Vector2f& size);
		void setCornerRadius(GLfloat radius);
		void setResolution();
		void setFrameCount(int frame);

		void setCustomUniformsParameters(const std::map<std::string, std::string>& parameters);

		bool supportsTextureSize()
		{
			return mTextureSize != -1;
		}
		bool supportsCornerRadius()
		{
			return mCornerRadius != -1;
		}

		void deleteProgram();

	  private:
		void setUniformEx(const std::string& name, const std::string& value);

		GLuint mId = 0;   // no program: GL never names one 0
		bool linkStatus = false;
		GLint mPositionAttribute = -1;
		GLint mColorAttribute = -1;
		GLint mTexCoordAttribute = -1;
		GLint mvpUniform = -1;

		GLint mSaturation = -1;
		GLint mTextureSize = -1;
		GLint mOutputSize = -1;
		GLint mOutputOffset = -1;
		GLint mInputSize = -1;
		GLint mResolution = -1;
		GLint mCornerRadius = -1;
		GLint mFrameCount = -1;
		GLint mFrameDirection = -1;
		GLint mSamplerUniform = -1;
		bool mSamplerInitialized = false;
		GLuint mVertexArray = 0;

		// Anything that resets uniform state must call invalidateUniformCache().
		struct UniformCache
		{
			bool matrixValid = false;
			float matrix[16] = { 0 };

			bool saturationValid = false;
			GLfloat saturation = 0.0f;

			bool cornerRadiusValid = false;
			GLfloat cornerRadius = 0.0f;

			bool textureSizeValid = false;
			Vector2f textureSize;

			bool inputSizeValid = false;
			Vector2f inputSize;

			bool outputSizeValid = false;
			Vector2f outputSize;

			bool outputOffsetValid = false;
			Vector2f outputOffset;

			bool resolutionValid = false;
			Vector2f resolution;

			bool frameCountValid = false;
			int frameCount = -1;
		};

		UniformCache mUniformCache;

		void invalidateUniformCache()
		{
			mUniformCache = UniformCache();
		}

		struct UniformInfo
		{
			GLint location;
			GLenum type;
			// Last value uploaded, so unchanged parameters skip parsing and the GL call.
			enum class State
			{
				UNKNOWN,
				ZERO,
				VALUE
			};
			State state = State::UNKNOWN;
			std::string value;
		};

		std::map<std::string, UniformInfo> mCustomUniforms;
		std::vector<Shader> mAttachedShaders;

	  private:
		void findAttribsAndUniforms();
	};

}   // namespace Renderer

#endif   // ES_CORE_RENDERER_SHADER_H
