#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include "Log.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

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
