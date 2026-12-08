#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

namespace Renderer
{
	void GL3Renderer::drawLines(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		flushQuadBatch();
		const StreamRange range = uploadVertices(_vertices, _numVertices);
		useProgram(&shaderProgramColorNoTexture);
		drawStreamRange(GL_LINES, range, _srcBlendFactor, _dstBlendFactor);

	}   // drawLines

	//////////////////////////////////////////////////////////////////////////
	void GL3Renderer::drawSolidRectangle(const float _x, const float _y, const float _w, const float _h, const unsigned int _fillColor, const unsigned int _borderColor, float borderWidth, float cornerRadius)
	{
		if (cornerRadius == 0.0f)
		{
			if (_fillColor != 0)
				drawRect(_x + borderWidth, _y + borderWidth, _w - borderWidth - borderWidth, _h - borderWidth - borderWidth, _fillColor);

			if (_borderColor != 0 && borderWidth > 0)
			{
				drawRect(_x, _y, _w, borderWidth, _borderColor);
				drawRect(_x + _w - borderWidth, _y + borderWidth, borderWidth, _h - borderWidth, _borderColor);
				drawRect(_x, _y + _h - borderWidth, _w - borderWidth, borderWidth, _borderColor);
				drawRect(_x, _y + borderWidth, borderWidth, _h - borderWidth - borderWidth, _borderColor);
			}
			return;
		}

		flushQuadBatch();
		bindTexture(0);
		useProgram(&shaderProgramColorNoTexture);

		auto inner = createRoundRect(_x + borderWidth, _y + borderWidth, _w - borderWidth - borderWidth, _h - borderWidth - borderWidth, cornerRadius, _fillColor);

		if ((_fillColor) & 0xFFu)
		{
			const StreamRange innerRange = uploadVertices(inner.data(), inner.size());
			drawStreamRange(GL_TRIANGLE_FAN, innerRange, Blend::SRC_ALPHA, Blend::ONE_MINUS_SRC_ALPHA);
		}

		if ((_borderColor) & 0xFFu && borderWidth > 0)
		{
			auto outer = createRoundRect(_x, _y, _w, _h, cornerRadius, _borderColor);

			setStencil(inner.data(), inner.size());
			GL3_CALL(glStencilFunc(GL_NOTEQUAL, 1, ~0u));

			const StreamRange outerRange = uploadVertices(outer.data(), outer.size());
			drawStreamRange(GL_TRIANGLE_FAN, outerRange, Blend::SRC_ALPHA, Blend::ONE_MINUS_SRC_ALPHA);

			disableStencil();
		}

		setBlendState(false);
	}

	void GL3Renderer::drawTriangleStrips(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor, bool verticesChanged)
	{
		if (_vertices == nullptr || _numVertices == 0)
			return;

		if (worldViewIs2D)
		{
			bool batchable = true;
			QuadBatchShader batchShader = QuadBatchShader::NO_TEXTURE;
			if (boundTexture != 0)
			{
				// Mirrors the shader selection of the unbatched path below.
				if (boundTextureInfo == nullptr)
					batchable = false;
				else if (isAlphaTexture(boundTextureInfo->type))
				{
					// Alpha atlases (fonts) have a fast built-in shader, but a
					// custom shader (outline, shadow...) must take precedence.
					batchShader = QuadBatchShader::ALPHA_TEXTURE;
					batchable = _vertices->customShader == nullptr;
				}
				else
				{
					batchShader = QuadBatchShader::COLOR_TEXTURE;
					batchable = _vertices->customShader == nullptr && _vertices->saturation == 1.0f && _vertices->cornerRadius == 0.0f;
				}
			}

			// verticesChanged is irrelevant here: _vertices still holds the data.
			if (batchable)
			{
				if (_numVertices == 4)
				{
					queueQuads(_vertices, 1, 4, 0, _srcBlendFactor, _dstBlendFactor, batchShader);
					return;
				}

				if (isDegenerateQuadStrip(_vertices, _numVertices))
				{
					queueQuads(_vertices, _numVertices / 6, 6, 1, _srcBlendFactor, _dstBlendFactor, batchShader);
					return;
				}
			}
		}

		flushQuadBatch();

		StreamRange range;
		if (!verticesChanged && lastStreamRange.valid && lastStreamRange.generation == streamBufferGeneration &&
		    lastStreamRange.vertexCount == static_cast<GLsizei>(_numVertices))
			range = lastStreamRange;
		else
			range = uploadVertices(_vertices, _numVertices, true);

		if (!range.valid)
			return;

		// Setup shader
		if (boundTexture != 0)
		{
			const bool hasCustomShader = _vertices->customShader != nullptr && !_vertices->customShader->path.empty();

			if (boundTextureInfo != nullptr && isAlphaTexture(boundTextureInfo->type) && !hasCustomShader)
				useProgram(&shaderProgramAlpha);
			else
			{
				const bool useFastShader = !hasCustomShader && _vertices->saturation == 1.0f && _vertices->cornerRadius == 0.0f;
				ShaderProgram* shader = useFastShader ? &shaderProgramColorTextureFast : &shaderProgramColorTexture;

				if (hasCustomShader)
				{
					ShaderProgram* customShader = getShaderProgram(_vertices->customShader->path);
					if (customShader != nullptr)
						shader = customShader;
				}

				useProgram(shader);

				if (!useFastShader || hasCustomShader)
				{
					// Update uniforms used by the full built-in path and arbitrary custom shaders.
					shader->setSaturation(_vertices->saturation);
					shader->setCornerRadius(_vertices->cornerRadius);
					shader->setResolution();
					shader->setFrameCount(Renderer::getCurrentFrame());

					if (shader->supportsTextureSize() && boundTextureInfo != nullptr)
					{
						shader->setInputSize(boundTextureInfo->size);
						shader->setTextureSize(boundTextureInfo->size);
					}

					if (_numVertices > 0)
					{
						Vector2f vec = _vertices[_numVertices - 1].pos;
						if (_numVertices == 4)
						{
							vec.x() -= _vertices[0].pos.x();
							vec.y() -= _vertices[0].pos.y();
						}

						// Inverted rendering
						if (_vertices[_numVertices - 1].tex.y() == 1 && _vertices[0].tex.y() == 0)
							vec.y() = -vec.y();

						shader->setOutputSize(vec);
						shader->setOutputOffset(_vertices[0].pos);
					}

					if (hasCustomShader)
						shader->setCustomUniformsParameters(_vertices->customShader->parameters);
				}
			}
		}
		else
			useProgram(&shaderProgramColorNoTexture);

		// Reuse both the first vertex and count from the previous upload when verticesChanged is false.
		drawStreamRange(GL_TRIANGLE_STRIP, range, _srcBlendFactor, _dstBlendFactor);

	}   // drawTriangleStrips

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::drawTriangleFan(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		flushQuadBatch();
		const StreamRange range = uploadVertices(_vertices, _numVertices);

		// Setup shader
		if (boundTexture != 0)
		{
			if (boundTextureInfo != nullptr && isAlphaTexture(boundTextureInfo->type))
				useProgram(&shaderProgramAlpha);
			else
			{
				if (_vertices->saturation == 1.0f)
					useProgram(&shaderProgramColorTextureFast);
				else
				{
					useProgram(&shaderProgramColorTexture);
					shaderProgramColorTexture.setSaturation(_vertices->saturation);
					shaderProgramColorTexture.setCornerRadius(0.0f);
				}
			}
		}
		else
			useProgram(&shaderProgramColorNoTexture);

		drawStreamRange(GL_TRIANGLE_FAN, range, _srcBlendFactor, _dstBlendFactor);
	}
}   // namespace Renderer
