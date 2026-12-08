#include "RendererGL3Internal.h"

#include "Log.h"

#include <set>
#include <string>

bool _GLCheckError(const char* _funcName)
{
	const GLenum errorCode = glGetError();
	if (errorCode != GL_NO_ERROR)
	{
		LOG(LogError) << "GL error: " << _funcName << " failed with error code: " << errorCode;
		return false;
	}

	return true;
}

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

	// Append-only streaming ring state. The capacity and head are reset whenever
	// the backing storage is orphaned or recreated.
	size_t streamRingCapacity = 0;
	size_t streamRingHead = 0;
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
