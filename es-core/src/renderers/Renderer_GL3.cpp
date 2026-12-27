#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"
#include "Log.h"

#include <stdexcept>
#include <string>
#include <vector>

namespace Renderer
{
	GL3Renderer::GL3Renderer()
	    : mFrameBuffer(-1)
	{
	}

	unsigned int GL3Renderer::getWindowFlags()
	{
		return SDL_WINDOW_OPENGL;

	}   // getWindowFlags

	//////////////////////////////////////////////////////////////////////////

#if defined(USE_GLES)
	namespace
	{
		struct ESContextVersion
		{
			int major;
			int minor;
		};

		// Highest first.
		const ESContextVersion ES_CONTEXT_LADDER[] = { { 3, 2 }, { 3, 1 }, { 3, 0 } };
		const int ES_CONTEXT_LADDER_COUNT = sizeof(ES_CONTEXT_LADDER) / sizeof(ES_CONTEXT_LADDER[0]);
	}   // namespace
#endif

	void GL3Renderer::setupWindow()
	{
#if defined(USE_GLES)
		// createContext() walks back down the ladder if the driver refuses this.
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, ES_CONTEXT_LADDER[0].major);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, ES_CONTEXT_LADDER[0].minor);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif

		SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
		// GL_DEPTH_TEST is never enabled, so no depth attachment is requested.
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);

	}   // setupWindow

	//////////////////////////////////////////////////////////////////////////
	std::string GL3Renderer::getDriverName()
	{
#if defined(USE_GLES)
		return "OPENGL ES 3.0";
#else
		return "OPENGL 3.3";
#endif
	}

	// The context owns every GL object the renderer creates. createContext() may
	// downgrade the ES context; destroyContext() releases the caches before the
	// context itself so no GL call happens after SDL_GL_DestroyContext.
	void GL3Renderer::createContext()
	{
		sdlContext = SDL_GL_CreateContext(getSDLWindow());

#if defined(USE_GLES)
		// setupWindow() asked for the top of the ladder; walk down until one is accepted.
		for (int i = 1; i < ES_CONTEXT_LADDER_COUNT && sdlContext == nullptr; ++i)
		{
			LOG(LogInfo) << "OpenGL ES " << ES_CONTEXT_LADDER[i - 1].major << "." << ES_CONTEXT_LADDER[i - 1].minor
			             << " context unavailable (" << SDL_GetError() << "), trying "
			             << ES_CONTEXT_LADDER[i].major << "." << ES_CONTEXT_LADDER[i].minor;

			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, ES_CONTEXT_LADDER[i].major);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, ES_CONTEXT_LADDER[i].minor);
			SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);

			sdlContext = SDL_GL_CreateContext(getSDLWindow());
		}
#endif

		if (sdlContext == nullptr)
		{
			const std::string error = "Unable to create " + getDriverName() + " context: " + SDL_GetError();
			LOG(LogError) << error;
			throw std::runtime_error(error);
		}

		if (!SDL_GL_MakeCurrent(getSDLWindow(), sdlContext))
		{
			const std::string error = "Unable to activate " + getDriverName() + " context: " + SDL_GetError();
			LOG(LogError) << error;
			SDL_GL_DestroyContext(sdlContext);
			sdlContext = nullptr;
			throw std::runtime_error(error);
		}

#ifdef _WIN32
		if (!loadGlFunctions())
			throw std::runtime_error("The graphics driver does not have OpenGL 3.3");
#endif

		int contextMajor = 0;
		int contextMinor = 0;
		int contextProfile = 0;
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &contextMajor);
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &contextMinor);
		SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &contextProfile);
#if defined(USE_GLES)
		if (contextMajor < 3 || contextProfile != SDL_GL_CONTEXT_PROFILE_ES)
#else
		if (contextMajor < 3 || (contextMajor == 3 && contextMinor < 3) || contextProfile != SDL_GL_CONTEXT_PROFILE_CORE)
#endif
		{
			const std::string error = "Requested " + getDriverName() + " but SDL created context " + std::to_string(contextMajor) + "." + std::to_string(contextMinor);
			LOG(LogError) << error;
			SDL_GL_DestroyContext(sdlContext);
			sdlContext = nullptr;
			throw std::runtime_error(error);
		}

		detectGLCapabilities();

		const std::string vendor = glGetString(GL_VENDOR) ? (const char*)glGetString(GL_VENDOR) : "";
		const std::string renderer = glGetString(GL_RENDERER) ? (const char*)glGetString(GL_RENDERER) : "";
		const std::string version = glGetString(GL_VERSION) ? (const char*)glGetString(GL_VERSION) : "";
		const std::string shaders = glGetString(GL_SHADING_LANGUAGE_VERSION) ? (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION) : "";
		std::string extensions;
		GLint extensionCount = 0;
		glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
		for (GLint i = 0; i < extensionCount; ++i)
		{
			const GLubyte* extension = glGetStringi(GL_EXTENSIONS, i);
			if (extension != nullptr)
			{
				if (!extensions.empty())
					extensions += ' ';
				extensions += reinterpret_cast<const char*>(extension);
			}
		}

		LOG(LogInfo) << "GL vendor:   " << vendor;
		LOG(LogInfo) << "GL renderer: " << renderer;
		LOG(LogInfo) << "GL version:  " << version;
		LOG(LogInfo) << "GL shading:  " << shaders;
		LOG(LogInfo) << "GL exts:     " << extensions;

		setupDefaultShaders();
		setupVertexBuffer();
		setupPixelUploadBuffers();
		resetStateCaches();

		GL3_CALL(glClearColor(0.0f, 0.0f, 0.0f, 1.0f));
		GL3_CALL(glClearStencil(0));

		GL3_CALL(glActiveTexture(GL_TEXTURE0));

		GL3_CALL(glPixelStorei(GL_PACK_ALIGNMENT, 1));
		GL3_CALL(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));

	}   // createContext

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::resetCache()
	{
		flushQuadBatch();
		useProgram(nullptr);
		bindTexture(0);
		resetStateCaches();

		resetCustomShaders();

		if (mShaderTexture != 0)
		{
			destroyTexture(mShaderTexture);
			mShaderTexture = 0;
		}

		if (mShaderTexture2 != 0)
		{
			destroyTexture(mShaderTexture2);
			mShaderTexture2 = 0;
		}

		if (mShaderFrameBuffer2 != 0)
		{
			GL3_CALL(glDeleteFramebuffers(1, &mShaderFrameBuffer2));
			mShaderFrameBuffer2 = 0;
		}

		if (mFrameBuffer != (unsigned int)-1)
		{
			GL3_CALL(glDeleteFramebuffers(1, &mFrameBuffer));
			mFrameBuffer = -1;
		}
	}

	void GL3Renderer::destroyContext()
	{
		flushQuadBatch();
		LOG(LogInfo) << "GLES3 performance counters: queued quads=" << performanceCounters.submittedQuads
		             << ", batch draws=" << performanceCounters.batchFlushes
		             << " (single-quad=" << performanceCounters.singleQuadFlushes
		             << ", indexed=" << performanceCounters.indexedFlushes << ")"
		             << ", stream orphans=" << performanceCounters.streamOrphans
		             << ", quads per draw=" << (performanceCounters.batchFlushes > 0 ? (double)performanceCounters.submittedQuads / (double)performanceCounters.batchFlushes : 0.0)
		             << ", PBO uploads=" << performanceCounters.pboUploads
		             << ", direct large-upload fallbacks=" << performanceCounters.pboFallbacks;
		resetCache();

		shaderProgramColorTexture.deleteProgram();
		shaderProgramColorTextureFast.deleteProgram();
		shaderProgramColorNoTexture.deleteProgram();
		shaderProgramAlpha.deleteProgram();

		destroyPixelUploadBuffers();

		if (quadIndexBuffer != 0)
		{
			GL3_CALL(glDeleteBuffers(1, &quadIndexBuffer));
			quadIndexBuffer = 0;
		}

		if (vertexBuffer != 0)
		{
			GL3_CALL(glDeleteBuffers(1, &vertexBuffer));
			vertexBuffer = 0;
			streamRing = {};
			lastStreamRange = StreamRange();
			quadBatch = QuadBatch();
			packedScratch.clear();
			packedScratch.shrink_to_fit();
		}

		if (!_textures.empty())
		{
			std::vector<GLuint> textureNames;
			textureNames.reserve(_textures.size());
			for (auto& texture : _textures)
			{
				textureNames.push_back(texture.first);
				delete texture.second;
			}
			GL3_CALL(glDeleteTextures(static_cast<GLsizei>(textureNames.size()), textureNames.data()));
			_textures.clear();
		}
		boundTexture = 0;
		boundTextureInfo = nullptr;

		SDL_GL_DestroyContext(sdlContext);
		sdlContext = nullptr;

	}   // destroyContext
}   // namespace Renderer
