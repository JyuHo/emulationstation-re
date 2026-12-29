#pragma once
// The C++ code that es-utils/src/gl replaced: Renderer_GL3.cpp, RendererGL3*.cpp and Shader*.cpp. Only the window is not
// there. What was already in Rust at that time, such as the rectangles that wait, comes from OldQuads.h and OldShaders.h.

#include "OldGlParts.h"

#define GL3_CALL(Function) (Function)
#define SHADER_GL_CALL(Function) (Function)
#define GL_API_LABEL "OPENGL "

namespace Renderer
{
	struct GLCapabilities
	{
		int  majorVersion = 3;
		int  minorVersion = 0;

		// Core in ES 3.2, otherwise GL_KHR_debug.
		bool debugOutput = false;

		bool isAtLeast(const int major, const int minor) const
		{
			return majorVersion > major || (majorVersion == major && minorVersion >= minor);
		}
	};

	const GLCapabilities& getGLCapabilities();

	// Must be called after the context is current, before any capability is queried.
	void detectGLCapabilities();
}

namespace Renderer
{
	class Shader
	{
	  public:
		static Shader createShader(GLenum type, const std::string& source);
		void deleteShader();

		GLuint id = 0;   // no shader yet: GL never names one 0
		bool compileStatus = false;

	  private:
		// Compiles source into id, a shader that glCreateShader made with the same type
		// (GL_VERTEX_SHADER or GL_FRAGMENT_SHADER).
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
		void findAttribsAndUniforms();

		GLuint mId = 0;   // no program: GL never names one 0
		bool linkStatus = false;

		// Attribute and uniform locations found by findAttribsAndUniforms() after the link.
		// -1 means the GLSL source does not declare it: its setter then does nothing, and the
		// supportsXxx() queries above tell the renderer which optional features the shader has.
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

		// Values last uploaded to the program, so the setters can skip unchanged writes (ShaderSetters.cpp).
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
	};

}   // namespace Renderer

namespace Renderer
{
	struct TextureInfo
	{
		GLenum type;
		Vector2f size;
		unsigned int mipLevels = 1;
		size_t memorySize = 0;
	};

	struct StreamRange
	{
		GLint first = 0;
		GLsizei vertexCount = 0;
		uint64_t generation = 0;
		bool valid = false;
	};

	struct QuadBatch
	{
		// Four world-space vertices per quad, in triangle-strip order.
		std::vector<GpuVertex> vertices;
		unsigned int texture = 0;
		Blend::Factor sourceBlend = Blend::SRC_ALPHA;
		Blend::Factor destinationBlend = Blend::ONE_MINUS_SRC_ALPHA;
		EsQuadTexture kind = EsQuadTexture::None;
		bool active = false;
	};

	struct GLES30PerformanceCounters
	{
		uint64_t submittedQuads = 0;
		uint64_t drawCalls = 0;
		uint64_t batchFlushes = 0;
		uint64_t singleQuadFlushes = 0;
		uint64_t indexedFlushes = 0;
		uint64_t streamOrphans = 0;
		uint64_t pboUploads = 0;
		uint64_t pboFallbacks = 0;
	};

	// A .glslp chain is a list of programs plus the parameters declared by the preset.
	class ShaderBatch : public std::vector<ShaderProgram*>
	{
	  public:
		static ShaderBatch* getShaderBatch(const char* shaderFile);

		std::map<std::string, std::string> parameters;
	};

	struct GLES30StateCache
	{
		bool blendKnown = false;
		bool blendEnabled = false;
		bool blendFactorsKnown = false;
		GLenum blendSource = GL_ONE;
		GLenum blendDestination = GL_ZERO;

		bool scissorKnown = false;
		bool scissorEnabled = false;
		bool scissorRectKnown = false;
		Rect scissorRect;

		bool viewportKnown = false;
		Rect viewport;
	};

	// Context, matrices and capabilities.
	extern SDL_GLContext sdlContext;
	extern Transform4x4f projectionMatrix;
	extern Transform4x4f worldViewMatrix;
	extern Transform4x4f mvpMatrix;
	extern bool mvpMatrixStale;
	extern bool worldViewIs2D;
	extern GLCapabilities glCapabilities;

	// Built-in programs cover the common draw paths; custom programs are cached by
	// path in RendererGL3ShaderCache.cpp.
	extern ShaderProgram shaderProgramColorTexture;
	extern ShaderProgram shaderProgramColorTextureFast;
	extern ShaderProgram shaderProgramColorNoTexture;
	extern ShaderProgram shaderProgramAlpha;
	extern ShaderProgram* currentProgram;

	// The stream ring is append-only: ranges written earlier in the frame are not
	// overwritten until the storage is orphaned, so unsynchronized mapping is safe.
	extern GLuint vertexBuffer;
	extern StreamRange lastStreamRange;
	extern uint64_t streamBufferGeneration;
	extern EsStream streamRing;
	extern bool streamRingMapSupported;
	extern std::vector<GpuVertex> packedScratch;
	extern GLuint quadIndexBuffer;

	// Pending CPU-quads and the per-frame counters exposed through RenderStats.
	extern QuadBatch quadBatch;
	extern GLES30PerformanceCounters performanceCounters;

	// Shadowed GL state. It is only valid for the context that created it, and
	// resetStateCaches() clears it when a context is created or becomes current.
	extern GLES30StateCache stateCache;

	// TextureInfo is owned by _textures; bindTexture caches the entry next to the GL
	// name so the draw path never has to look it up again.
	extern std::unordered_map<unsigned int, TextureInfo*> _textures;
	extern unsigned int boundTexture;
	extern TextureInfo* boundTextureInfo;

	// Post-processing ping-pong targets, kept across frames.
	extern unsigned int mShaderTexture;
	extern unsigned int mShaderTexture2;
	extern GLuint mShaderFrameBuffer2;

	// Setup and teardown shared by the context lifecycle.
	void setupDefaultShaders();
	void setupVertexBuffer();
	void setupPixelUploadBuffers();
	void destroyPixelUploadBuffers();
	void resetCustomShaders();

	// Shader lookup and state helpers used by more than one translation unit.
	ShaderProgram* getShaderProgram(const std::string& shaderFile);
	bool isAlphaTexture(const GLenum type);
	bool isFramebufferComplete(const GLenum target);
	const Transform4x4f& getMvpMatrix();
	void useProgram(ShaderProgram* program);
	void useProgram(ShaderProgram* program, const Transform4x4f& matrix);

	// GL state cache.
	void setBlendState(const bool enabled, const GLenum source = GL_ONE, const GLenum destination = GL_ZERO);
	void setScissorState(const bool enabled, const Rect& rectangle = Rect());
	void setViewportState(const Rect& viewport);
	void resetStateCaches();
	void applyBlendFactors(const Blend::Factor source, const Blend::Factor destination);

	// Streamed vertex submission and quad batching.
	StreamRange uploadVertices(const Vertex* vertices, const size_t vertexCount, const bool updateLastRange = false);
	// False when the strip cannot be drawn with others
	bool queueStrip(const Vertex* vertices, const size_t vertexCount, const Blend::Factor source, const Blend::Factor destination);
	void flushQuadBatch();
	void drawStreamRange(const GLenum mode, const StreamRange& range, const Blend::Factor source, const Blend::Factor destination);
}   // namespace Renderer

namespace Renderer
{
	class GL3Renderer
	{
	  public:
		std::vector<std::pair<std::string, std::string>> getDriverInformation();

		void createContext();
		void destroyContext();

		void resetCache();

		unsigned int createTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data);
		unsigned int createMipmappedTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data);
		void destroyTexture(const unsigned int _texture);
		void updateTexture(const unsigned int _texture, const Texture::Type _type, const unsigned int _x, const unsigned _y, const unsigned int _width, const unsigned int _height, void* _data);
		void bindTexture(const unsigned int _texture);

		void drawLines(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);
		void drawTriangleStrips(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA, bool verticesChanged = true);
		void drawTriangleFan(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);
		void drawSolidRectangle(const float _x, const float _y, const float _w, const float _h, const unsigned int _fillColor, const unsigned int _borderColor, float borderWidth = 1, float cornerRadius = 0);

		void setProjection(const Transform4x4f& _projection);
		void setMatrix(const Transform4x4f& _matrix);
		void setViewport(const Rect& _viewport);
		void setScissor(const Rect& _scissor);

		void setStencil(const Vertex* _vertices, const unsigned int _numVertices);
		void disableStencil();

		void swapBuffers();

		void postProcessShader(const std::string& path, const float _x, const float _y, const float _w, const float _h, const std::map<std::string, std::string>& parameters, unsigned int* data = nullptr);

		size_t getTotalMemUsage();

		bool supportShaders()
		{
			return true;
		}
		bool shaderSupportsCornerSize(const std::string& shader);

		RenderStats getRenderStats();
		void resetRenderStats();
		std::vector<unsigned char> picture(int width, int height);

	  private:
		unsigned int createTextureInternal(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data, const bool _mipmapped);
		unsigned int mFrameBuffer = -1;
	};

	extern std::string SHADER_VERSION_STRING;
}   // namespace Renderer

namespace Renderer
{
	// Every object below is shared by the renderer translation units and declared
	// extern in RendererGL3Internal.h. Keeping the definitions together makes the
	// GL state lifetime obvious and avoids one copy per responsibility file.
	SDL_GLContext sdlContext = nullptr;

	Transform4x4f projectionMatrix = Transform4x4f::Identity();   // NOLINT(bugprone-throwing-static-initialization)
	Transform4x4f worldViewMatrix = Transform4x4f::Identity();    // NOLINT(bugprone-throwing-static-initialization)
	Transform4x4f mvpMatrix = Transform4x4f::Identity();          // NOLINT(bugprone-throwing-static-initialization)
	// mvpMatrix is rebuilt on demand; batched quads never need it.
	bool mvpMatrixStale = false;
	// Batched quads are pre-transformed on the CPU when the world-view matrix is a
	// plain 2D affine transform, so setMatrix() does not have to break the batch.
	bool worldViewIs2D = true;

	ShaderProgram shaderProgramColorTexture;       // NOLINT(bugprone-throwing-static-initialization)
	ShaderProgram shaderProgramColorTextureFast;   // NOLINT(bugprone-throwing-static-initialization)
	ShaderProgram shaderProgramColorNoTexture;     // NOLINT(bugprone-throwing-static-initialization)
	ShaderProgram shaderProgramAlpha;              // NOLINT(bugprone-throwing-static-initialization)
	ShaderProgram* currentProgram = nullptr;

	GLuint vertexBuffer = 0;

	StreamRange lastStreamRange;
	uint64_t streamBufferGeneration = 1;

	// Append-only streaming ring state, reset whenever the backing storage is
	// orphaned or recreated.
	EsStream streamRing = { 0, 0 };
	bool streamRingMapSupported = true;

	// Reused across every upload so the hot path never touches the allocator.
	std::vector<GpuVertex> packedScratch;

	GLuint quadIndexBuffer = 0;

	QuadBatch quadBatch;
	GLES30PerformanceCounters performanceCounters;

	GLES30StateCache stateCache;   // NOLINT(bugprone-throwing-static-initialization)

	std::unordered_map<unsigned int, TextureInfo*> _textures;

	unsigned int boundTexture = 0;
	// Resolved alongside boundTexture to keep it out of the per-draw path.
	TextureInfo* boundTextureInfo = nullptr;

	// Second ping-pong target for multi-pass post-processing, kept across frames.
	unsigned int mShaderTexture = 0;
	unsigned int mShaderTexture2 = 0;
	GLuint mShaderFrameBuffer2 = 0;

	GLCapabilities glCapabilities;

	static bool hasExtension(const std::set<std::string>& extensions, const char* name)
	{
		return extensions.find(name) != extensions.cend();
	}

	void detectGLCapabilities()
	{
		glCapabilities = GLCapabilities();

		// Reports what the driver created, which may exceed what was requested.
		GLint major = 0;
		GLint minor = 0;
		while (glGetError() != GL_NO_ERROR)
			;
		glGetIntegerv(GL_MAJOR_VERSION, &major);
		glGetIntegerv(GL_MINOR_VERSION, &minor);
		if (glGetError() == GL_NO_ERROR && major >= 3)
		{
			glCapabilities.majorVersion = major;
			glCapabilities.minorVersion = minor;
		}

		std::set<std::string> extensions;
		GLint extensionCount = 0;
		glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
		for (GLint i = 0; i < extensionCount; ++i)
		{
			const GLubyte* extension = glGetStringi(GL_EXTENSIONS, i);
			if (extension != nullptr)
				extensions.insert(reinterpret_cast<const char*>(extension));
		}
		while (glGetError() != GL_NO_ERROR)
			;

#if defined(USE_GLES)
		glCapabilities.debugOutput = glCapabilities.isAtLeast(3, 2) || hasExtension(extensions, "GL_KHR_debug");
#else
		glCapabilities.debugOutput = glCapabilities.isAtLeast(4, 3) || hasExtension(extensions, "GL_KHR_debug");
#endif

		LOG(LogInfo) << GL_API_LABEL "context: " << glCapabilities.majorVersion << "." << glCapabilities.minorVersion;
		LOG(LogInfo) << " KHR_debug:    " << (glCapabilities.debugOutput ? "yes" : "no");
	}

	const GLCapabilities& getGLCapabilities()
	{
		return glCapabilities;
	}
}   // namespace Renderer

namespace Renderer
{
	void GL3Renderer::createContext()
	{
		sdlContext = reinterpret_cast<SDL_GLContext>(1);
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
	}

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

		sdlContext = nullptr;

	}   // destroyContext
}   // namespace Renderer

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

	void GL3Renderer::swapBuffers()
	{
		flushQuadBatch();
		useProgram(nullptr);

		GL3_CALL(glBindFramebuffer(GL_FRAMEBUFFER, 0));
		const GLenum discardedAttachments[] = { GL_DEPTH, GL_STENCIL };
		GL3_CALL(glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, discardedAttachments));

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

namespace Renderer
{
	namespace
	{
		const size_t STREAM_RING_VERTICES = 65536;
		const size_t STREAM_RING_QUADS = STREAM_RING_VERTICES / 4;
		const size_t MAX_BATCH_QUADS = 1024;
		const size_t MAX_BATCH_VERTICES = MAX_BATCH_QUADS * 4;

		static_assert(sizeof(GpuVertex) == sizeof(EsCorner) && offsetof(GpuVertex, col) == offsetof(EsCorner, color));

		EsCorner* toRust(GpuVertex* corners)
		{
			return reinterpret_cast<EsCorner*>(corners);
		}

		void orphanStreamRing()
		{
			GL3_CALL(glBufferData(GL_ARRAY_BUFFER, streamRing.capacity * sizeof(GpuVertex), nullptr, GL_STREAM_DRAW));
			++streamBufferGeneration;
			++performanceCounters.streamOrphans;
		}

		// Reserves ring storage and lets fill() write it, directly into mapped memory
		// when possible; ranges start on a multiple of four for the index buffer.
		template <typename Fill>
		StreamRange streamVertices(const size_t vertexCount, Fill fill)
		{
			static_assert(sizeof(GpuVertex) == 20, "GLES3 packed vertex must remain 20 bytes");

			StreamRange range;
			if (vertexCount == 0 || vertexBuffer == 0)
				return range;

			if (vertexCount > static_cast<size_t>(std::numeric_limits<GLsizei>::max()) / sizeof(GpuVertex))
				return range;

			GL3_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

			bool isNew = false;
			const size_t first = es_stream_reserve(&streamRing, vertexCount, &isNew);
			if (isNew)
				orphanStreamRing();

			const GLintptr offset = static_cast<GLintptr>(first * sizeof(GpuVertex));
			const GLsizeiptr size = static_cast<GLsizeiptr>(vertexCount * sizeof(GpuVertex));

			bool written = false;
			if (streamRingMapSupported)
			{
				void* mapped = glMapBufferRange(GL_ARRAY_BUFFER, offset, size,
				    GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
				if (mapped != nullptr)
				{
					fill(static_cast<GpuVertex*>(mapped));
					written = glUnmapBuffer(GL_ARRAY_BUFFER) == GL_TRUE;
				}
				else
				{
					while (glGetError() != GL_NO_ERROR)
						;
					LOG(LogWarning) << "OpenGL ES 3.0 stream buffer mapping failed; using glBufferSubData";
					streamRingMapSupported = false;
				}
			}

			if (!written)
			{
				packedScratch.resize(vertexCount);
				fill(packedScratch.data());
				GL3_CALL(glBufferSubData(GL_ARRAY_BUFFER, offset, size, packedScratch.data()));
			}

			range.first = static_cast<GLint>(first);
			range.vertexCount = static_cast<GLsizei>(vertexCount);
			range.generation = streamBufferGeneration;
			range.valid = true;
			return range;
		}

		void setupQuadIndexBuffer()
		{
			// One entry per ring quad slot; batches offset into this buffer.
			std::vector<GLushort> indices(STREAM_RING_QUADS * 6);
			es_quads_indices(static_cast<uint16_t>(STREAM_RING_QUADS), indices.data());

			GL3_CALL(glGenBuffers(1, &quadIndexBuffer));
			if (quadIndexBuffer == 0)
			{
				LOG(LogWarning) << "Unable to create the OpenGL ES quad index buffer; falling back to expanded quad batching";
				return;
			}

			GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadIndexBuffer));

			while (glGetError() != GL_NO_ERROR)
				;
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLushort), indices.data(), GL_STATIC_DRAW);
			if (glGetError() != GL_NO_ERROR)
			{
				LOG(LogWarning) << "Unable to upload the OpenGL ES quad index buffer; falling back to expanded quad batching";
				GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
				GL3_CALL(glDeleteBuffers(1, &quadIndexBuffer));
				quadIndexBuffer = 0;
				return;
			}

			GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
		}
	}   // namespace

	StreamRange uploadVertices(const Vertex* vertices, const size_t vertexCount, const bool updateLastRange)
	{
		if (vertices == nullptr || vertexCount == 0)
			return StreamRange();

		const StreamRange range = streamVertices(vertexCount, [vertices, vertexCount](GpuVertex* out)
		    { es_corners_pack(toRust(vertices, vertexCount), toRust(out)); });

		if (range.valid && updateLastRange)
			lastStreamRange = range;

		return range;
	}

	void setupVertexBuffer()
	{
		GL3_CALL(glGenBuffers(1, &vertexBuffer));
		GL3_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

		streamBufferGeneration = 1;
		streamRing = {};
		streamRingMapSupported = true;
		lastStreamRange = StreamRange();
		quadBatch = QuadBatch();
		performanceCounters = GLES30PerformanceCounters();

		quadBatch.vertices.reserve(MAX_BATCH_VERTICES);
		packedScratch.reserve(MAX_BATCH_QUADS * 6);

		setupQuadIndexBuffer();

	}   // setupVertexBuffer

	void flushQuadBatch()
	{
		if (!quadBatch.active || quadBatch.vertices.empty())
			return;

		ShaderProgram* program = &shaderProgramColorNoTexture;
		if (quadBatch.kind == EsQuadTexture::Color)
			program = &shaderProgramColorTextureFast;
		else if (quadBatch.kind == EsQuadTexture::Alpha)
			program = &shaderProgramAlpha;

		// Vertices are already in world space.
		useProgram(program, projectionMatrix);

		const GpuVertex* batched = quadBatch.vertices.data();
		const size_t quadCount = quadBatch.vertices.size() / 4;

		if (quadIndexBuffer != 0)
		{
			const StreamRange range = streamVertices(quadCount * 4, [batched, quadCount](GpuVertex* out)
			    { memcpy(out, batched, quadCount * 4 * sizeof(GpuVertex)); });

			if (range.valid)
			{
				const size_t indexOffset = static_cast<size_t>(range.first / 4) * 6 * sizeof(GLushort);
				applyBlendFactors(quadBatch.sourceBlend, quadBatch.destinationBlend);
				GL3_CALL(glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(quadCount * 6),
				    GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(indexOffset))));   // NOLINT(performance-no-int-to-ptr)
				++performanceCounters.drawCalls;
				++performanceCounters.indexedFlushes;
			}
		}
		else
		{
			const StreamRange range = streamVertices(quadCount * 6, [batched, quadCount](GpuVertex* out)
			    { es_quads_triangles({ reinterpret_cast<const EsCorner*>(batched), quadCount * 4 }, toRust(out)); });

			drawStreamRange(GL_TRIANGLES, range, quadBatch.sourceBlend, quadBatch.destinationBlend);
		}

		if (quadCount == 1)
			++performanceCounters.singleQuadFlushes;

		++performanceCounters.batchFlushes;
		quadBatch.vertices.clear();
		quadBatch.active = false;
	}

	static EsQuadTexture boundTextureKind()
	{
		if (boundTexture == 0)
			return EsQuadTexture::None;
		if (boundTextureInfo == nullptr)
			return EsQuadTexture::Missing;
		return isAlphaTexture(boundTextureInfo->type) ? EsQuadTexture::Alpha : EsQuadTexture::Color;
	}

	bool queueStrip(const Vertex* vertices, const size_t vertexCount, const Blend::Factor source, const Blend::Factor destination)
	{
		const EsQuadTexture kind = boundTextureKind();
		EsQuads quads = es_quads_waiting(toRust(vertices, vertexCount), kind);
		if (quads.count == 0)
			return false;

		if (quadBatch.active && (quadBatch.texture != boundTexture || quadBatch.sourceBlend != source || quadBatch.destinationBlend != destination || quadBatch.kind != kind))
			flushQuadBatch();

		performanceCounters.submittedQuads += quads.count;

		// As many as the batch can take each time
		for (size_t left = quads.count; left > 0; left -= quads.count)
		{
			quadBatch.texture = boundTexture;
			quadBatch.sourceBlend = source;
			quadBatch.destinationBlend = destination;
			quadBatch.kind = kind;
			quadBatch.active = true;

			const size_t base = quadBatch.vertices.size();
			quads.count = std::min(left, (MAX_BATCH_VERTICES - base) / 4);
			quadBatch.vertices.resize(base + quads.count * 4);
			es_quads_put(reinterpret_cast<const float*>(&worldViewMatrix), toRust(vertices, quads.count * quads.step), quads, toRust(&quadBatch.vertices[base]));
			vertices += quads.count * quads.step;

			if (quadBatch.vertices.size() >= MAX_BATCH_VERTICES)
				flushQuadBatch();
		}

		// The caller's most recent strip now lives in the batch, so the
		// verticesChanged == false reuse path must not replay an older upload.
		lastStreamRange.valid = false;
		return true;
	}
}   // namespace Renderer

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

		// verticesChanged is irrelevant here: _vertices still holds the data.
		if (worldViewIs2D && queueStrip(_vertices, _numVertices, _srcBlendFactor, _dstBlendFactor))
			return;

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

					float size[2];
					es_corners_size(toRust(_vertices, _numVertices), &size);
					shader->setOutputSize(Vector2f(size[0], size[1]));
					shader->setOutputOffset(_vertices[0].pos);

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

namespace Renderer
{
	namespace
	{
		// Three PBO slots keep up to three large uploads in flight without waiting on
		// a fence; a slot is reused only after its fence has signaled. Small uploads
		// stay on the direct glTexSubImage2D path.
		struct PixelUploadSlot
		{
			GLuint buffer = 0;
			GLsync fence = nullptr;
			size_t capacity = 0;
		};

		std::array<PixelUploadSlot, 3> pixelUploadSlots;
		const size_t PIXEL_UPLOAD_THRESHOLD = 256 * 1024;

		GLenum convertTextureType(const Texture::Type _type)
		{
			switch (_type)
			{
			case Texture::RGBA:
			{
				return GL_RGBA;
			}
			break;
			case Texture::ALPHA:
			{
				return GL_RED;
			}
			break;
			default:
			{
				return GL_ZERO;
			}
			}

		}   // convertTextureType

		GLenum convertTextureInternalFormat(const Texture::Type _type)
		{
			return _type == Texture::ALPHA ? GL_R8 : GL_RGBA8;
		}

		bool uploadTextureWithPixelBuffer(const GLenum type, const unsigned int x, const unsigned int y,
		    const unsigned int width, const unsigned int height, const void* data, const size_t dataSize)
		{
			if (data == nullptr || dataSize < PIXEL_UPLOAD_THRESHOLD)
				return false;

			PixelUploadSlot* available = nullptr;
			for (auto& slot : pixelUploadSlots)
			{
				if (slot.buffer == 0)
					continue;

				if (slot.fence != nullptr)
				{
					const GLenum status = glClientWaitSync(slot.fence, 0, 0);
					if (status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED)
					{
						GL3_CALL(glDeleteSync(slot.fence));
						slot.fence = nullptr;
					}
					else if (status == GL_WAIT_FAILED)
					{
						LOG(LogWarning) << "OpenGL ES 3.0 pixel upload fence wait failed; orphaning the slot";
						while (glGetError() != GL_NO_ERROR)
							;
						GL3_CALL(glDeleteSync(slot.fence));
						slot.fence = nullptr;
						slot.capacity = 0;
					}
					else
						continue;
				}

				available = &slot;
				break;
			}

			// Never wait for a video upload slot. The direct path is preferable to
			// stalling the render thread when all three transfers are still in flight.
			if (available == nullptr)
				return false;

			GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, available->buffer));
			if (available->capacity < dataSize)
			{
				GL3_CALL(glBufferData(GL_PIXEL_UNPACK_BUFFER, dataSize, nullptr, GL_STREAM_DRAW));
				available->capacity = dataSize;
			}

			void* mapped = glMapBufferRange(GL_PIXEL_UNPACK_BUFFER, 0, dataSize,
			    GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);
			if (mapped == nullptr)
			{
				GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0));
				while (glGetError() != GL_NO_ERROR)
					;
				return false;
			}

			memcpy(mapped, data, dataSize);
			if (glUnmapBuffer(GL_PIXEL_UNPACK_BUFFER) != GL_TRUE)
			{
				GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0));
				return false;
			}

			GL3_CALL(glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, type, GL_UNSIGNED_BYTE, nullptr));
			available->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
			if (available->fence == nullptr)
				available->capacity = 0;   // Force storage orphaning before this buffer is reused.
			GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0));
			++performanceCounters.pboUploads;
			return true;
		}
	}   // namespace

	void setupPixelUploadBuffers()
	{
		GLuint buffers[3] = {};
		GL3_CALL(glGenBuffers(static_cast<GLsizei>(pixelUploadSlots.size()), buffers));
		for (size_t i = 0; i < pixelUploadSlots.size(); ++i)
		{
			pixelUploadSlots[i].buffer = buffers[i];
			pixelUploadSlots[i].fence = nullptr;
			pixelUploadSlots[i].capacity = 0;
		}
	}

	void destroyPixelUploadBuffers()
	{
		GLuint buffers[3] = {};
		GLsizei count = 0;
		for (auto& slot : pixelUploadSlots)
		{
			if (slot.fence != nullptr)
			{
				GL3_CALL(glDeleteSync(slot.fence));
				slot.fence = nullptr;
			}
			if (slot.buffer != 0)
				buffers[count++] = slot.buffer;
			slot = PixelUploadSlot();
		}
		if (count > 0)
			GL3_CALL(glDeleteBuffers(count, buffers));
	}

	bool isAlphaTexture(const GLenum _type)
	{
		return _type == GL_RED;
	}

	bool isFramebufferComplete(const GLenum _target)
	{
		const GLenum status = glCheckFramebufferStatus(_target);
		if (status == GL_FRAMEBUFFER_COMPLETE)
			return true;

		LOG(LogError) << "OpenGL ES 3.0 framebuffer is incomplete, status " << status;
		return false;
	}

	//////////////////////////////////////////////////////////////////////////

	unsigned int GL3Renderer::createTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return createTextureInternal(_type, _linear, _repeat, _width, _height, _data, false);
	}

	unsigned int GL3Renderer::createMipmappedTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return createTextureInternal(_type, _linear, _repeat, _width, _height, _data, true);
	}

	unsigned int GL3Renderer::createTextureInternal(const Texture::Type _type, const bool _linear, const bool _repeat,
	    const unsigned int _width, const unsigned int _height, void* _data, const bool _mipmapped)
	{
		flushQuadBatch();
		const GLenum type = convertTextureType(_type);
		const GLenum internalFormat = convertTextureInternalFormat(_type);

		if (_width == 0 || _height == 0)
		{
			LOG(LogError) << "CreateTexture error: texture dimensions must be non-zero";
			return 0;
		}

		unsigned int levels = 1;
		if (_mipmapped)
		{
			unsigned int dimension = std::max(_width, _height);
			while (dimension > 1)
			{
				dimension /= 2;
				++levels;
			}
		}

		unsigned int texture = 0;
		GL3_CALL(glGenTextures(1, &texture));

		if (texture == 0)
		{
			LOG(LogError) << "CreateTexture error: glGenTextures failed ";
			return 0;
		}

		bindTexture(0);
		bindTexture(texture);

		GL3_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, _repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE));
		GL3_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, _repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE));
		GL3_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, _mipmapped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR));
		GL3_CALL(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, _linear ? GL_LINEAR : GL_NEAREST));

		while (glGetError() != GL_NO_ERROR)
			;
		glTexStorage2D(GL_TEXTURE_2D, levels, internalFormat, _width, _height);
		GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0));

		if (_type == Texture::ALPHA && _data == nullptr)
		{
			const size_t texelCount = static_cast<size_t>(_width) * static_cast<size_t>(_height);
			std::vector<uint8_t> alphaData(texelCount, 0);
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, type, GL_UNSIGNED_BYTE, alphaData.data());
		}
		else if (_data != nullptr)
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, _width, _height, type, GL_UNSIGNED_BYTE, _data);

		if (_mipmapped && _data != nullptr)
			glGenerateMipmap(GL_TEXTURE_2D);

		if (glGetError() != GL_NO_ERROR)
		{
			LOG(LogError) << "CreateTexture error: immutable texture allocation or upload failed";
			bindTexture(0);
			GL3_CALL(glDeleteTextures(1, &texture));
			return 0;
		}

		size_t memorySize = 0;
		unsigned int levelWidth = _width;
		unsigned int levelHeight = _height;
		const size_t bytesPerTexel = isAlphaTexture(type) ? 1 : 4;
		for (unsigned int level = 0; level < levels; ++level)
		{
			memorySize += static_cast<size_t>(levelWidth) * static_cast<size_t>(levelHeight) * bytesPerTexel;
			levelWidth = std::max(1u, levelWidth / 2);
			levelHeight = std::max(1u, levelHeight / 2);
		}

		auto info = new TextureInfo();
		info->type = type;
		info->size = Vector2f(_width, _height);
		info->mipLevels = levels;
		info->memorySize = memorySize;
		_textures[texture] = info;

		// Still bound from the upload above, and cached before this entry existed.
		if (boundTexture == texture)
			boundTextureInfo = info;

		return texture;

	}   // createTextureInternal

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::destroyTexture(const unsigned int _texture)
	{
		// Without a context, every texture is already gone with it (destroyContext). This also
		// covers textures released by static destructors at exit, when _textures may be destroyed.
		if (_texture == 0 || sdlContext == nullptr)
			return;

		auto it = _textures.find(_texture);
		if (it == _textures.cend())
		{
			LOG(LogWarning) << "DestroyTexture ignored unknown or stale texture " << _texture;
			return;
		}

		flushQuadBatch();
		if (boundTexture == _texture)
		{
			GL3_CALL(glBindTexture(GL_TEXTURE_2D, 0));
			boundTexture = 0;
			boundTextureInfo = nullptr;
		}

		delete it->second;
		_textures.erase(it);
		GL3_CALL(glDeleteTextures(1, &_texture));

	}   // destroyTexture

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::updateTexture(const unsigned int _texture, const Texture::Type _type, const unsigned int _x, const unsigned _y, const unsigned int _width, const unsigned int _height, void* _data)
	{
		const GLenum type = convertTextureType(_type);
		auto it = _textures.find(_texture);
		if (_texture == 0 || it == _textures.cend() || it->second == nullptr)
		{
			LOG(LogError) << "UpdateTexture error: unknown texture " << _texture;
			return;
		}

		TextureInfo* info = it->second;
		if (info->type != type)
		{
			LOG(LogError) << "UpdateTexture error: texture format does not match its allocation";
			return;
		}

		const unsigned int allocationWidth = static_cast<unsigned int>(info->size.x());
		const unsigned int allocationHeight = static_cast<unsigned int>(info->size.y());
		if (_x > allocationWidth || _y > allocationHeight ||
		    _width > allocationWidth - _x || _height > allocationHeight - _y)
		{
			LOG(LogError) << "UpdateTexture error: update region exceeds texture allocation";
			return;
		}

		flushQuadBatch();
		bindTexture(_texture);

		bool uploaded = false;
		bool largeUploadCandidate = false;
		if (_type == Texture::RGBA && _data != nullptr && _width > 0 && _height > 0 && _x == 0 && _y == 0 &&
		    _width == allocationWidth && _height == allocationHeight &&
		    static_cast<size_t>(_width) <= std::numeric_limits<size_t>::max() / 4 / static_cast<size_t>(_height))
		{
			const size_t dataSize = static_cast<size_t>(_width) * static_cast<size_t>(_height) * 4;
			largeUploadCandidate = dataSize >= PIXEL_UPLOAD_THRESHOLD;
			uploaded = uploadTextureWithPixelBuffer(type, _x, _y, _width, _height, _data, dataSize);
		}

		if (!uploaded)
		{
			if (largeUploadCandidate)
				++performanceCounters.pboFallbacks;
			GL3_CALL(glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0));
			GL3_CALL(glTexSubImage2D(GL_TEXTURE_2D, 0, _x, _y, _width, _height, type, GL_UNSIGNED_BYTE, _data));
		}

		if (info->mipLevels > 1)
			GL3_CALL(glGenerateMipmap(GL_TEXTURE_2D));
		bindTexture(0);

	}   // updateTexture

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::bindTexture(const unsigned int _texture)
	{
		if (boundTexture == _texture)
			return;

		flushQuadBatch();
		boundTexture = _texture;

		if (_texture == 0)
		{
			GL3_CALL(glBindTexture(GL_TEXTURE_2D, 0));
			boundTexture = 0;
			boundTextureInfo = nullptr;
		}
		else
		{
			GL3_CALL(glBindTexture(GL_TEXTURE_2D, _texture));
			boundTexture = _texture;

			auto it = _textures.find(_texture);
			boundTextureInfo = it != _textures.cend() ? it->second : nullptr;
		}

	}   // bindTexture
}   // namespace Renderer

namespace Renderer
{
	// Custom programs are shared by path and never owned by a draw call. The cache
	// survives resetCache() only long enough for its entries to be deleted there, so
	// every GL object a ShaderProgram owns is released while the context is current.
	namespace
	{
		std::map<std::string, ShaderProgram*> _customShaders;
		std::map<std::string, ShaderBatch*> _customShaderBatch;
	}   // namespace

	ShaderProgram* getShaderProgram(const std::string& shaderFile)
	{
		if (shaderFile.empty())
			return nullptr;

		auto it = _customShaders.find(shaderFile);
		if (it != _customShaders.cend())
			return it->second;

		ShaderProgram* customShader = new ShaderProgram();
		if (!customShader->loadFromFile(shaderFile))
		{
			delete customShader;
			customShader = nullptr;
		}

		_customShaders[shaderFile] = customShader;

		return customShader;
	}

	ShaderBatch* ShaderBatch::getShaderBatch(const char* shaderFile)
	{
		if (shaderFile == nullptr)
			return nullptr;

		auto it = _customShaderBatch.find(shaderFile);
		if (it != _customShaderBatch.cend())
			return it->second;

		std::string fullPath = ResourceManager::getInstance()->getResourcePath(shaderFile);

		ShaderBatch* ret = new ShaderBatch();

		// A .glslp preset is an INI-like list of shader passes followed by the
		// parameters those passes declare. A plain shader file is a one-pass batch.
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(fullPath));
		if (ext == ".glslp")
		{
			struct Preset
			{
				std::vector<std::string> shaders;
				std::map<std::string, std::string> parameters;
			} preset;

			es_shader_preset(
			    Utils::RustText::view(Utils::FileSystem::readAllText(fullPath)), &preset,
			    [](void* out, const uint8_t* data, size_t length)
			    { static_cast<Preset*>(out)->shaders.emplace_back(reinterpret_cast<const char*>(data), length); },
			    [](void* out, EsText name, EsText value)
			    { static_cast<Preset*>(out)->parameters[Utils::RustText::text(name)] = Utils::RustText::text(value); });

			const std::string path = Utils::FileSystem::getParent(fullPath);
			for (const auto& shader : preset.shaders)
			{
				ShaderProgram* customShader = getShaderProgram(Utils::FileSystem::resolveRelativePath(shader, path, true));
				if (customShader != nullptr)
					ret->push_back(customShader);
			}

			ret->parameters = preset.parameters;
		}
		else
		{
			ShaderProgram* customShader = getShaderProgram(fullPath);
			if (customShader != nullptr)
				ret->push_back(customShader);
		}

		_customShaderBatch[shaderFile] = ret;
		return ret;
	}

	void resetCustomShaders()
	{
		for (const auto& customShader : _customShaderBatch)
		{
			if (customShader.second != nullptr)
			{
				customShader.second->clear();
				delete customShader.second;
			}
		}

		_customShaderBatch.clear();

		for (const auto& customShader : _customShaders)
		{
			if (customShader.second != nullptr)
			{
				customShader.second->deleteProgram();
				delete customShader.second;
			}
		}

		_customShaders.clear();
	}

	bool GL3Renderer::shaderSupportsCornerSize(const std::string& shader)
	{
		ShaderProgram* customShader = getShaderProgram(shader);
		if (customShader == nullptr)
			customShader = &shaderProgramColorTexture;

		return customShader->supportsCornerRadius();
	}
}   // namespace Renderer

namespace Renderer
{
	void setupDefaultShaders()
	{
#if defined(USE_GLES)
		SHADER_VERSION_STRING = "#version 300 es\n";
#else
		SHADER_VERSION_STRING = "#version 330 core\n";
#endif

		LOG(LogInfo) << "GLSL version preprocessor :     " << SHADER_VERSION_STRING;

		const std::string vertexCompatibility = R"=====(
			#if __VERSION__ >= 130
			#define COMPAT_ATTRIBUTE in
			#define COMPAT_VARYING out
			#else
			#define COMPAT_ATTRIBUTE attribute
			#define COMPAT_VARYING varying
			#endif
		)=====";

		const std::string fragmentCompatibility = R"=====(
			#if __VERSION__ >= 130
			#define COMPAT_VARYING in
			#define COMPAT_TEXTURE texture
			#ifdef GL_ES
			out mediump vec4 FragColor;
			#else
			out vec4 FragColor;
			#endif
			#else
			#define COMPAT_VARYING varying
			#define COMPAT_TEXTURE texture2D
			#define FragColor gl_FragColor
			#endif
			#if __VERSION__ >= 300
			#define COMPAT_ALPHA(value) value.r
			#else
			#define COMPAT_ALPHA(value) value.a
			#endif
		)=====";

		// vertex shader (no texture)
		std::string vertexSourceNoTexture =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
			uniform   mat4 MVPMatrix;
			COMPAT_ATTRIBUTE vec2 VertexCoord;
			COMPAT_ATTRIBUTE vec4 COLOR;
			COMPAT_VARYING   vec4 v_col;
			void main(void)
			{
			    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
			    v_col       = COLOR;
			}
			)=====";

		// fragment shader (no texture)
		std::string fragmentSourceNoTexture =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
			#ifdef GL_ES
			precision mediump float;
			#endif

			COMPAT_VARYING vec4 v_col;

			void main(void)
			{
			    FragColor = v_col;
			}
			)=====";

		// Compile each shader, link them to make a full program
		auto vertexShaderNoTexture = Shader::createShader(GL_VERTEX_SHADER, vertexSourceNoTexture);
		auto fragmentShaderColorNoTexture = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceNoTexture);

		shaderProgramColorNoTexture.createShaderProgram(vertexShaderNoTexture, fragmentShaderColorNoTexture);

		// vertex shader (texture)
		std::string vertexSourceTexture =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
			uniform   mat4 MVPMatrix;
			COMPAT_ATTRIBUTE vec2 VertexCoord;
			COMPAT_ATTRIBUTE vec2 TexCoord;
			COMPAT_ATTRIBUTE vec4 COLOR;
			COMPAT_VARYING   vec2 v_tex;
			COMPAT_VARYING   vec4 v_col;
			COMPAT_VARYING   vec2 v_pos;

			void main(void)
			{
			    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
			    v_tex       = TexCoord;
			    v_col       = COLOR;
			    v_pos       = VertexCoord;
			}
			)=====";

		// fragment shader (texture)
		std::string fragmentSourceTexture =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
			#ifdef GL_ES
			precision mediump float;
			precision mediump sampler2D;
			#endif

			COMPAT_VARYING vec4 v_col;
			COMPAT_VARYING vec2 v_tex;
			COMPAT_VARYING vec2 v_pos;

			uniform sampler2D u_tex;
			uniform vec2      outputSize;
			uniform vec2      outputOffset;
			uniform float     saturation;
			uniform float     es_cornerRadius;

			void main(void)
			{
			    vec4 clr = COMPAT_TEXTURE(u_tex, v_tex);

			    if (saturation != 1.0) {
			        vec3 gray = vec3(dot(clr.rgb, vec3(0.34, 0.55, 0.11)));
			        vec3 blend = mix(gray, clr.rgb, saturation);
			        clr = vec4(blend, clr.a);
			    }

			    if (es_cornerRadius != 0.0) {
			        vec2 pos = abs(v_pos - outputOffset);
			        vec2 middle = vec2(abs(outputSize.x), abs(outputSize.y)) / 2.0;
			        vec2 center = abs(v_pos - outputOffset - middle);
			        vec2 q = center - middle + es_cornerRadius;
			        float distance = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - es_cornerRadius;

			        if (distance > 0.0) {
			            discard;
			        }
			        else if (pos.x >= 1.0 && pos.y >= 1.0 && pos.x <= outputSize.x - 1.0 && pos.y <= outputSize.y - 1.0) {
			            float pixelValue = 1.0 - smoothstep(-0.75, 0.5, distance);
			            clr.a *= pixelValue;
			        }
			    }

			    FragColor = clr * v_col;
			}
			)=====";

		// Compile each shader, link them to make a full program
		auto vertexShaderTexture = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTexture);
		auto fragmentShaderColorTexture = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceTexture);
		shaderProgramColorTexture.createShaderProgram(vertexShaderTexture, fragmentShaderColorTexture);

		// Common 4K artwork path: avoid saturation, rounded-corner, position-varying,
		// and dynamic-branch work when no effect requests those features.
		std::string vertexSourceTextureFast =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
			uniform   mat4 MVPMatrix;
			COMPAT_ATTRIBUTE vec2 VertexCoord;
			COMPAT_ATTRIBUTE vec2 TexCoord;
			COMPAT_ATTRIBUTE vec4 COLOR;
			COMPAT_VARYING   vec2 v_tex;
			COMPAT_VARYING   vec4 v_col;

			void main(void)
			{
			    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
			    v_tex       = TexCoord;
			    v_col       = COLOR;
			}
			)=====";

		std::string fragmentSourceTextureFast =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
			#ifdef GL_ES
			precision mediump float;
			precision mediump sampler2D;
			#endif

			COMPAT_VARYING vec4 v_col;
			COMPAT_VARYING vec2 v_tex;
			uniform sampler2D u_tex;

			void main(void)
			{
			    FragColor = COMPAT_TEXTURE(u_tex, v_tex) * v_col;
			}
			)=====";

		auto vertexShaderTextureFast = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTextureFast);
		auto fragmentShaderColorTextureFast = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceTextureFast);
		shaderProgramColorTextureFast.createShaderProgram(vertexShaderTextureFast, fragmentShaderColorTextureFast);

		// fragment shader (alpha texture)
		std::string fragmentSourceAlpha =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
			#ifdef GL_ES
			precision mediump float;
			precision mediump sampler2D;
			#endif

			COMPAT_VARYING vec4 v_col;
			COMPAT_VARYING vec2 v_tex;
			uniform sampler2D u_tex;

			void main(void)
			{
			    float alpha = COMPAT_ALPHA(COMPAT_TEXTURE(u_tex, v_tex));
			    FragColor = vec4(1.0, 1.0, 1.0, alpha) * v_col;
			}
			)=====";

		// The alpha fragment shader never reads v_pos.
		auto vertexShaderAlpha = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTextureFast);
		auto fragmentShaderAlpha = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceAlpha);

		shaderProgramAlpha.createShaderProgram(vertexShaderAlpha, fragmentShaderAlpha);

		useProgram(nullptr);

	}   // setupDefaultShaders
}   // namespace Renderer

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

namespace Renderer
{
	std::vector<std::pair<std::string, std::string>> GL3Renderer::getDriverInformation()
	{
		std::vector<std::pair<std::string, std::string>> info;

		// The detected context, not getDriverName(), which is a fixed identifier used to
		// persist the Renderer setting and cannot track the version actually created.
		info.push_back(std::pair<std::string, std::string>("GRAPHICS API",
		    std::string(GL_API_LABEL) + std::to_string(glCapabilities.majorVersion) + "." + std::to_string(glCapabilities.minorVersion)));

		const std::string vendor = glGetString(GL_VENDOR) ? (const char*)glGetString(GL_VENDOR) : "";
		if (!vendor.empty())
			info.push_back(std::pair<std::string, std::string>("VENDOR", vendor));

		const std::string renderer = glGetString(GL_RENDERER) ? (const char*)glGetString(GL_RENDERER) : "";
		if (!renderer.empty())
			info.push_back(std::pair<std::string, std::string>("RENDERER", renderer));

		const std::string version = glGetString(GL_VERSION) ? (const char*)glGetString(GL_VERSION) : "";
		if (!version.empty())
			info.push_back(std::pair<std::string, std::string>("VERSION", version));

		const std::string shaders = glGetString(GL_SHADING_LANGUAGE_VERSION) ? (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION) : "";
		if (!shaders.empty())
			info.push_back(std::pair<std::string, std::string>("GLSL", shaders));

		return info;
	}

	size_t GL3Renderer::getTotalMemUsage()
	{
		size_t total = 0;

		for (auto tex : _textures)
		{
			if (tex.first != 0 && tex.second)
				total += tex.second->memorySize;
		}

		return total;
	}

	RenderStats GL3Renderer::getRenderStats()
	{
		RenderStats stats;
		stats.quads = performanceCounters.submittedQuads;
		stats.draws = performanceCounters.drawCalls;
		stats.singleQuadDraws = performanceCounters.singleQuadFlushes;
		stats.indexedDraws = performanceCounters.indexedFlushes;
		stats.pboUploads = performanceCounters.pboUploads;
		return stats;
	}

	void GL3Renderer::resetRenderStats()
	{
		performanceCounters = GLES30PerformanceCounters();
	}

	std::vector<unsigned char> GL3Renderer::picture(const int width, const int height)
	{
		flushQuadBatch();

		if (width <= 0 || height <= 0)
			return {};

		std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
		GL3_CALL(glPixelStorei(GL_PACK_ALIGNMENT, 1));
		GL3_CALL(glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data()));

		// OpenGL reads bottom-up; flip into the top-down SDL surface.
		std::vector<unsigned char> flipped(pixels.size());
		const size_t stride = static_cast<size_t>(width) * 4;
		for (int y = 0; y < height; y++)
			memcpy(flipped.data() + static_cast<size_t>(y) * stride,
			    pixels.data() + static_cast<size_t>(height - 1 - y) * stride, stride);

		return flipped;
	}
}   // namespace Renderer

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
		if (id != 0 && compileStatus)
		{
			glDeleteShader(id);
			compileStatus = false;
			id = 0;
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

namespace Renderer
{
	static std::string appendVersionAndType(const std::string& shaderCode, const std::string& customDefines, const std::string& defaultVersion)
	{
		using Utils::RustText::view;
		std::string code;
		es_shader_code(view(shaderCode), view(customDefines), view(defaultVersion), &code, Utils::RustText::append);
		return code;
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

		if (mId != 0)
		{
			for (auto shader : mAttachedShaders)
				shader.deleteShader();

			mAttachedShaders.clear();

			SHADER_GL_CALL(glDeleteProgram(mId));
			mId = 0;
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

}   // namespace Renderer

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

namespace Renderer
{
	// Custom uniforms come from the theme shader parameters: a name and a value
	// that is parsed as a number, a boolean, a color or a string. Unknown names
	// are ignored, so a theme can ship parameters for a newer shader.
	void ShaderProgram::setCustomUniformsParameters(const std::map<std::string, std::string>& parameters)
	{
		// Reset values of custom uniforms that are not present in the parameters
		for (auto& item : mCustomUniforms)
		{
			if (parameters.find(item.first) != parameters.cend())
				continue;

			if (item.second.state == UniformInfo::State::ZERO)
				continue;

			item.second.state = UniformInfo::State::ZERO;
			item.second.value.clear();

			switch (item.second.type)
			{
			case GL_INT:
				SHADER_GL_CALL(glUniform1i(item.second.location, 0));
				break;
			case GL_FLOAT:
				SHADER_GL_CALL(glUniform1f(item.second.location, 0.0f));
				break;
			case GL_FLOAT_VEC2:
				SHADER_GL_CALL(glUniform2f(item.second.location, 0.0f, 0.0f));
				break;
			case GL_FLOAT_VEC4:
				SHADER_GL_CALL(glUniform4f(item.second.location, 0.0f, 0.0f, 0.0f, 0.0f));
				break;
			case GL_BOOL:
				SHADER_GL_CALL(glUniform1i(item.second.location, GL_FALSE));
				break;
			default:
				break;
			}
		}

		for (const auto& param : parameters)
			setUniformEx(param.first, param.second);
	}

	void ShaderProgram::setUniformEx(const std::string& name, const std::string& value)
	{
		auto it = mCustomUniforms.find(name);
		if (it == mCustomUniforms.cend())
			return;

		if (it->second.state == UniformInfo::State::VALUE && it->second.value == value)
			return;

		it->second.state = UniformInfo::State::VALUE;
		it->second.value = value;

		GLint location = it->second.location;

		switch (it->second.type)
		{
		case GL_INT:
			SHADER_GL_CALL(glUniform1i(location, Utils::String::toInteger(value)));
			break;
		case GL_FLOAT:
			SHADER_GL_CALL(glUniform1f(location, Utils::String::toFloat(value)));
			break;
		case GL_BOOL:
			SHADER_GL_CALL(glUniform1i(location, Utils::String::toBoolean(value) ? GL_TRUE : GL_FALSE));
			break;
		case GL_FLOAT_VEC2:
		{
			auto size = Vector2f::parseString(value);
			SHADER_GL_CALL(glUniform2f(location, size.x(), size.y()));
		}
		break;
		case GL_FLOAT_VEC4:
		{
			float numbers[4];
			es_shader_four_numbers(Utils::RustText::view(value), &numbers);
			SHADER_GL_CALL(glUniform4f(location, numbers[0], numbers[1], numbers[2], numbers[3]));
		}
		break;
		}
	}
}   // namespace Renderer

