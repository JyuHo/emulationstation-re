#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include "Log.h"
#include "utils/RustText.h"

namespace Renderer
{
	static void setEffectCorners(Vertex (&vertices)[4], const EsEffectArea& area, const bool isTurned)
	{
		float corners[4][4];
		es_effect_corners(&area, isTurned, &corners);
		for (int i = 0; i < 4; ++i)
		{
			vertices[i] = { { corners[i][0], corners[i][1] }, { corners[i][2], corners[i][3] }, 0xFFFFFFFF };
			vertices[i].pos.round();
		}
	}

	// The pass chain ping-pongs between two cached targets. Renderer state is saved
	// once and restored on every exit path so a failed pass cannot leak GL state.
	void GL3Renderer::postProcessShader(const std::string& path, const float _x, const float _y, const float _w, const float _h, const std::map<std::string, std::string>& parameters, unsigned int* data)
	{
		flushQuadBatch();

		if (getScreenRotate() != 0 && getScreenRotate() != 2)
			return;

		ShaderBatch* shaderBatch = ShaderBatch::getShaderBatch(path.c_str());
		if (shaderBatch == nullptr || shaderBatch->size() == 0)
			return;

		if (mFrameBuffer == (unsigned int)-1)
			GL3_CALL(glGenFramebuffers(1, &mFrameBuffer));

		if (mFrameBuffer == 0 || mFrameBuffer == static_cast<unsigned int>(-1))
			return;

		float textureScale = 1.0f;

		// Special hack for single-pass blur shader -> Texture downscaling
		if (path == ":/shaders/blur.glsl" && data == nullptr)
		{
			auto it = parameters.find("blur");
			if (it != parameters.cend())
				textureScale = es_effect_smaller_for_blur(Utils::RustText::view(it->second));
		}

		EsEffectArea area;
		const float place[4] = { _x, _y, _w, _h };
		if (!es_effect_area(&place, textureScale, &area))
			return;

		const int x = area.x;
		const int y = area.y;
		const int w = area.width;
		const int h = area.height;
		const int tw = area.pictureWidth;
		const int th = area.pictureHeight;

		const bool multiTarget = shaderBatch->size() > 1 || data != nullptr;
		// With data, the final pass lands in the target that is handed to the caller,
		// so that one must be a fresh texture; every other target is cached.
		const bool returnsFirst = data != nullptr && (shaderBatch->size() - 1) % 2 == 1;
		const bool returnsSecond = data != nullptr && !returnsFirst;

		// Reuse a cached target only when its allocation matches the requested size;
		// otherwise release it and allocate the new dimensions.
		auto cachedTarget = [&](unsigned int& cache) -> unsigned int
		{
			if (cache != 0)
			{
				auto it = _textures.find(cache);
				if (it != _textures.cend() && it->second->size.x() == tw && it->second->size.y() == th)
					return cache;

				if (it != _textures.cend())
					destroyTexture(cache);
				cache = 0;
			}

			cache = createTexture(Renderer::Texture::RGBA, true, false, tw, th, nullptr);
			return cache;
		};

		const unsigned int nTextureID = returnsFirst
		    ? createTexture(Renderer::Texture::RGBA, true, false, tw, th, nullptr)
		    : cachedTarget(mShaderTexture);

		if (nTextureID == 0)
			return;

		unsigned int nTexture2 = 0;

		// Destroys the targets created for this call, except `keep` (the result).
		auto releaseTargets = [&](const unsigned int keep)
		{
			if (nTextureID != mShaderTexture && nTextureID != keep)
				destroyTexture(nTextureID);
			if (nTexture2 != 0 && nTexture2 != mShaderTexture2 && nTexture2 != keep)
				destroyTexture(nTexture2);
		};

		if (multiTarget)
		{
			if (mShaderFrameBuffer2 == 0)
				GL3_CALL(glGenFramebuffers(1, &mShaderFrameBuffer2));

			nTexture2 = returnsSecond
			    ? createTexture(Renderer::Texture::RGBA, true, false, tw, th, nullptr)
			    : cachedTarget(mShaderTexture2);

			if (mShaderFrameBuffer2 == 0 || nTexture2 == 0)
			{
				LOG(LogError) << "Unable to allocate OpenGL post-processing framebuffer resources";
				releaseTargets(0);
				bindTexture(0);
				return;
			}
		}

		int height = getScreenHeight();

		auto oldProgram = currentProgram;
		auto oldMatrix = worldViewMatrix;
		const GLES30StateCache oldState = stateCache;

		setScissorState(false);
		setBlendState(false);

		auto restoreRendererState = [&oldState]()
		{
			if (oldState.blendEnabled)
				setBlendState(true, oldState.blendSource, oldState.blendDestination);
			else
				setBlendState(false);

			if (oldState.scissorEnabled)
				setScissorState(true, oldState.scissorRect);
			else
				setScissorState(false);
		};

		setMatrix(Transform4x4f::Identity());

		// Parameters in the glslp, overridden by the theme. Built once for every pass.
		std::map<std::string, std::string> mergedParameters;
		const std::map<std::string, std::string>* passParameters = &parameters;
		if (!shaderBatch->parameters.empty())
		{
			mergedParameters = shaderBatch->parameters;
			for (const auto& entry : parameters)
				mergedParameters[entry.first] = entry.second;

			passParameters = &mergedParameters;
		}

		Vertex vertices[4];

		if (shaderBatch->size() == 1 && data == nullptr)
			setEffectCorners(vertices, area, getScreenRotate() == 2);
		else
			setEffectCorners(vertices, { 0, height - h, w, h, tw, th }, false);

		StreamRange postProcessRange = uploadVertices(vertices, 4);
		if (!postProcessRange.valid)
		{
			releaseTargets(0);
			setMatrix(oldMatrix);
			useProgram(oldProgram);
			restoreRendererState();
			return;
		}

		bool framebufferComplete = true;
		// The first pass blits the screen into the first target; every later pass
		// samples the previous target and draws into the other one.
		for (int i = 0; i < (int)shaderBatch->size(); i++)
		{
			auto customShader = shaderBatch->at(i);

			if (i == 0)
			{
				bindTexture(nTextureID);

				GL3_CALL(glBindFramebuffer(GL_READ_FRAMEBUFFER, 0));
				GL3_CALL(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mFrameBuffer));
				GL3_CALL(glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, nTextureID, 0));
				if (!isFramebufferComplete(GL_DRAW_FRAMEBUFFER))
				{
					framebufferComplete = false;
					break;
				}

				const GLenum colorAttachment = GL_COLOR_ATTACHMENT0;
				GL3_CALL(glInvalidateFramebuffer(GL_DRAW_FRAMEBUFFER, 1, &colorAttachment));

				if (getScreenRotate() == 2)
					GL3_CALL(glBlitFramebuffer(x, y, x + w, y + h, 0, 0, tw, th, GL_COLOR_BUFFER_BIT, GL_NEAREST));
				else
					GL3_CALL(glBlitFramebuffer(x, height - y - h, x + w, height - y, 0, 0, tw, th, GL_COLOR_BUFFER_BIT, GL_NEAREST));

				if (!multiTarget)
					GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
				else
				{
					GL3_CALL(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mShaderFrameBuffer2));
					GL3_CALL(glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, nTexture2, 0));
					if (!isFramebufferComplete(GL_DRAW_FRAMEBUFFER))
					{
						framebufferComplete = false;
						break;
					}
				}
			}
			else
			{
				bindTexture(i % 2 == 1 ? nTexture2 : nTextureID);

				if (i == (int)shaderBatch->size() - 1 && data == nullptr)
				{
					// This is the last shader in the batch.
					setEffectCorners(vertices, area, getScreenRotate() == 2);

					postProcessRange = uploadVertices(vertices, 4);
					if (!postProcessRange.valid)
					{
						framebufferComplete = false;
						break;
					}

					GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
				}
				else
					GL3_CALL(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, i % 2 == 1 ? mFrameBuffer : mShaderFrameBuffer2));
			}

			useProgram(customShader);

			customShader->setSaturation(1.0f);
			customShader->setCornerRadius(0.0f);
			customShader->setTextureSize(Vector2f(tw, th));
			customShader->setInputSize(Vector2f(tw, th));
			customShader->setOutputSize(vertices[3].pos);
			customShader->setOutputOffset(vertices[0].pos);
			customShader->setResolution();
			customShader->setFrameCount(Renderer::getCurrentFrame());
			customShader->setCustomUniformsParameters(*passParameters);

			setBlendState(false);
			GL3_CALL(glDrawArrays(GL_TRIANGLE_STRIP, postProcessRange.first, postProcessRange.vertexCount));
		}

		if (!framebufferComplete)
		{
			GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
			bindTexture(0);
			releaseTargets(0);
			useProgram(nullptr);
			setMatrix(oldMatrix);
			useProgram(oldProgram);
			restoreRendererState();
			return;
		}

		if (data != nullptr)
		{
			// Detach from both cached framebuffers so they do not keep the
			// caller-owned texture's storage alive.
			GL3_CALL(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mFrameBuffer));
			GL3_CALL(glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0));
			GL3_CALL(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mShaderFrameBuffer2));
			GL3_CALL(glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0));
			GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));

			*data = returnsFirst ? nTextureID : nTexture2;
			releaseTargets(*data);
		}
		else
			releaseTargets(0);

		bindTexture(0);
		useProgram(nullptr);
		setMatrix(oldMatrix);
		useProgram(oldProgram);
		restoreRendererState();
	}
}   // namespace Renderer
