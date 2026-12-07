#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include "Log.h"
#include "Settings.h"

namespace Renderer
{
	namespace
	{
		GLenum convertBlendFactor(const Blend::Factor _blendFactor)
		{
			switch (_blendFactor)
			{
			case Blend::ZERO:
			{
				return GL_ZERO;
			}
			break;
			case Blend::ONE:
			{
				return GL_ONE;
			}
			break;
			case Blend::SRC_COLOR:
			{
				return GL_SRC_COLOR;
			}
			break;
			case Blend::ONE_MINUS_SRC_COLOR:
			{
				return GL_ONE_MINUS_SRC_COLOR;
			}
			break;
			case Blend::SRC_ALPHA:
			{
				return GL_SRC_ALPHA;
			}
			break;
			case Blend::ONE_MINUS_SRC_ALPHA:
			{
				return GL_ONE_MINUS_SRC_ALPHA;
			}
			break;
			case Blend::DST_COLOR:
			{
				return GL_DST_COLOR;
			}
			break;
			case Blend::ONE_MINUS_DST_COLOR:
			{
				return GL_ONE_MINUS_DST_COLOR;
			}
			break;
			case Blend::DST_ALPHA:
			{
				return GL_DST_ALPHA;
			}
			break;
			case Blend::ONE_MINUS_DST_ALPHA:
			{
				return GL_ONE_MINUS_DST_ALPHA;
			}
			break;
			default:
			{
				return GL_ZERO;
			}
			}

		}   // convertBlendFactor
	}   // namespace

	// All GL state that is expensive to query is shadowed in stateCache. Setters are
	// no-ops when the requested value already matches, which lets draw paths call
	// them unconditionally. Blend factors are tracked separately from the enable bit
	// because glBlendFuncSeparate is only needed when the factors change, not on
	// every draw. The cache is reset whenever a context is created or becomes
	// current, so it never describes another context's state.
	void setBlendState(const bool enabled, const GLenum source, const GLenum destination)
	{
		if (!stateCache.blendKnown || stateCache.blendEnabled != enabled)
		{
			GL3_CALL(enabled ? glEnable(GL_BLEND) : glDisable(GL_BLEND));
			stateCache.blendKnown = true;
			stateCache.blendEnabled = enabled;
		}

		if (enabled && (!stateCache.blendFactorsKnown || stateCache.blendSource != source || stateCache.blendDestination != destination))
		{
			// Separate alpha factors keep the framebuffer alpha correct for the transparent
			// control center window; RGB blending is unchanged when the window is opaque.
			GL3_CALL(glBlendFuncSeparate(source, destination, GL_ONE, GL_ONE_MINUS_SRC_ALPHA));
			stateCache.blendFactorsKnown = true;
			stateCache.blendSource = source;
			stateCache.blendDestination = destination;
		}
	}

	// The rectangle may only be uploaded while scissor testing is enabled; deferring
	// it avoids a call for every component that clears its scissor.
	void setScissorState(const bool enabled, const Rect& rectangle)
	{
		if (enabled && (!stateCache.scissorRectKnown || stateCache.scissorRect.x != rectangle.x || stateCache.scissorRect.y != rectangle.y || stateCache.scissorRect.w != rectangle.w || stateCache.scissorRect.h != rectangle.h))
		{
			GL3_CALL(glScissor(rectangle.x, rectangle.y, rectangle.w, rectangle.h));
			stateCache.scissorRect = rectangle;
			stateCache.scissorRectKnown = true;
		}

		if (!stateCache.scissorKnown || stateCache.scissorEnabled != enabled)
		{
			GL3_CALL(enabled ? glEnable(GL_SCISSOR_TEST) : glDisable(GL_SCISSOR_TEST));
			stateCache.scissorKnown = true;
			stateCache.scissorEnabled = enabled;
		}
	}

	// Viewport changes are rare and the fields are compared one by one to avoid
	// redundant driver work.
	void setViewportState(const Rect& viewport)
	{
		if (stateCache.viewportKnown && stateCache.viewport.x == viewport.x && stateCache.viewport.y == viewport.y &&
		    stateCache.viewport.w == viewport.w && stateCache.viewport.h == viewport.h)
			return;

		GL3_CALL(glViewport(viewport.x, viewport.y, viewport.w, viewport.h));
		stateCache.viewport = viewport;
		stateCache.viewportKnown = true;
	}

	void resetStateCaches()
	{
		stateCache = GLES30StateCache();
		setBlendState(false);
		setScissorState(false);
	}

	void applyBlendFactors(const Blend::Factor source, const Blend::Factor destination)
	{
		const bool blend = source != Blend::ONE && destination != Blend::ONE;
		setBlendState(blend, convertBlendFactor(source), convertBlendFactor(destination));
	}

	void drawStreamRange(const GLenum mode, const StreamRange& range, const Blend::Factor source, const Blend::Factor destination)
	{
		++performanceCounters.drawCalls;
		if (!range.valid)
			return;

		applyBlendFactors(source, destination);
		GL3_CALL(glDrawArrays(mode, range.first, range.vertexCount));
	}

	const Transform4x4f& getMvpMatrix()
	{
		if (mvpMatrixStale)
		{
			mvpMatrix = projectionMatrix * worldViewMatrix;
			mvpMatrixStale = false;
		}

		return mvpMatrix;
	}

	// The program's uniform cache drops the upload when the matrix is unchanged.
	void useProgram(ShaderProgram* program, const Transform4x4f& matrix)
	{
		if (program != currentProgram)
		{
			if (program == nullptr && currentProgram != nullptr)
				currentProgram->unSelect();

			currentProgram = program;

			if (currentProgram != nullptr)
				currentProgram->select(vertexBuffer, quadIndexBuffer);
		}

		if (currentProgram != nullptr)
			currentProgram->setMatrix(matrix);
	}

	void useProgram(ShaderProgram* program)
	{
		if (program == nullptr)
			useProgram(nullptr, mvpMatrix);
		else
			useProgram(program, getMvpMatrix());
	}

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setProjection(const Transform4x4f& _projection)
	{
		flushQuadBatch();
		projectionMatrix = _projection;
		mvpMatrixStale = true;
	}   // setProjection

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setMatrix(const Transform4x4f& _matrix)
	{
		// No flush: queued quads are already in world space.
		worldViewMatrix = _matrix;
		// worldViewMatrix.round();
		mvpMatrixStale = true;

		// z and w must pass through untouched for a CPU transform to match the GPU.
		const float* m = reinterpret_cast<const float*>(&worldViewMatrix);
		worldViewIs2D = m[2] == 0.0f && m[6] == 0.0f && m[14] == 0.0f &&
		    m[3] == 0.0f && m[7] == 0.0f && m[15] == 1.0f;
	}   // setMatrix

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setViewport(const Rect& _viewport)
	{
		flushQuadBatch();
		// glViewport starts at the bottom left of the window.
		setViewportState(Rect(_viewport.x, getWindowHeight() - _viewport.y - _viewport.h, _viewport.w, _viewport.h));

	}   // setViewport

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setScissor(const Rect& _scissor)
	{
		flushQuadBatch();
		if ((_scissor.x == 0) && (_scissor.y == 0) && (_scissor.w == 0) && (_scissor.h == 0))
			setScissorState(false);
		else
		{
			// glScissor starts at the bottom left of the window.
			setScissorState(true, Rect(_scissor.x, getWindowHeight() - _scissor.y - _scissor.h, _scissor.w, _scissor.h));
		}

	}   // setScissor

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setSwapInterval()
	{
		// vsync
		if (Settings::getInstance()->getBool("VSync"))
		{
			// SDL_GL_SetSwapInterval(0) for immediate updates (no vsync, default),
			// 1 for updates synchronized with the vertical retrace,
			// or -1 for late swap tearing.
			// SDL_GL_SetSwapInterval returns 0 on success, -1 on error.
			// if vsync is requested, try normal vsync; if that doesn't work, try late swap tearing
			// if that doesn't work, report an error
			if (!SDL_GL_SetSwapInterval(1) && !SDL_GL_SetSwapInterval(-1))
				LOG(LogWarning) << "Tried to enable vsync, but failed! (" << SDL_GetError() << ")";
		}
		else
			SDL_GL_SetSwapInterval(0);

	}   // setSwapInterval

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::swapBuffers()
	{
		flushQuadBatch();
		useProgram(nullptr);

		GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
		const GLenum discardedAttachments[] = { GL_DEPTH, GL_STENCIL };
		GL3_CALL(glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, discardedAttachments));

		SDL_GL_SwapWindow(getSDLWindow());
		// Clearing stencil with color lets tiled GPUs start the frame without loading it.
		GL3_CALL(glClearColor(0.0f, 0.0f, 0.0f, Renderer::isTransparentWindow() ? 0.0f : 1.0f));
		GL3_CALL(glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT));
	}   // swapBuffers

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setStencil(const Vertex* _vertices, const unsigned int _numVertices)
	{
		flushQuadBatch();
		const StreamRange range = uploadVertices(_vertices, _numVertices);
		if (!range.valid)
			return;

		useProgram(&shaderProgramColorNoTexture);

		GL3_CALL(glEnable(GL_STENCIL_TEST));
		GL3_CALL(glClear(GL_STENCIL_BUFFER_BIT));

		GL3_CALL(glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE));

		GL3_CALL(glStencilFunc(GL_ALWAYS, 1, ~0u));
		GL3_CALL(glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE));

		setBlendState(true, convertBlendFactor(Blend::SRC_ALPHA), convertBlendFactor(Blend::ONE_MINUS_SRC_ALPHA));
		GL3_CALL(glDrawArrays(GL_TRIANGLE_FAN, range.first, range.vertexCount));
		setBlendState(false);

		GL3_CALL(glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE));

		GL3_CALL(glStencilFunc(GL_EQUAL, 1, ~0u));
		GL3_CALL(glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP));
	}

	void GL3Renderer::disableStencil()
	{
		flushQuadBatch();
		GL3_CALL(glDisable(GL_STENCIL_TEST));
	}
}   // namespace Renderer
