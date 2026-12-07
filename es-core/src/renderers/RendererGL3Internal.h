#pragma once
#ifndef ES_CORE_RENDERER_GL3_INTERNAL_H
#define ES_CORE_RENDERER_GL3_INTERNAL_H

// Shared state for the GL3 renderer translation units. The renderer used to be a
// single file whose statics were reachable from every helper; splitting it by
// responsibility keeps those objects defined in RendererGL3Shared.cpp and only
// declares them here. Every definition must stay in that one file.

#include "GlHeaders.h"
#include "Renderer.h"
#include "Shader.h"
#include "math/Transform4x4f.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef NDEBUG
#define GL3_CALL(Function) GL_CHECK_ERROR(Function)
#else
#define GL3_CALL(Function) (Function)
#endif

#if defined(USE_GLES)
#define GL_API_LABEL "OPENGL ES "
#else
#define GL_API_LABEL "OPENGL "
#endif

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

	enum class QuadBatchShader
	{
		NO_TEXTURE,
		COLOR_TEXTURE,
		ALPHA_TEXTURE
	};

	struct QuadBatch
	{
		// Four world-space vertices per quad, in triangle-strip order.
		std::vector<GpuVertex> vertices;
		unsigned int texture = 0;
		Blend::Factor sourceBlend = Blend::SRC_ALPHA;
		Blend::Factor destinationBlend = Blend::ONE_MINUS_SRC_ALPHA;
		QuadBatchShader shader = QuadBatchShader::NO_TEXTURE;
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
	extern size_t streamRingCapacity;
	extern size_t streamRingHead;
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
	void queueQuads(const Vertex* vertices, const size_t quadCount, const size_t stride, const size_t offset,
	    const Blend::Factor source, const Blend::Factor destination, const QuadBatchShader shader);
	bool isDegenerateQuadStrip(const Vertex* vertices, const size_t vertexCount);
	void flushQuadBatch();
	void drawStreamRange(const GLenum mode, const StreamRange& range, const Blend::Factor source, const Blend::Factor destination);
}   // namespace Renderer

#endif
