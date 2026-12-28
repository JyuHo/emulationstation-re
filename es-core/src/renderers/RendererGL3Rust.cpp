#include "Renderer_GL3.h"

#include "RendererRust.h"
#include "VertexRust.h"
#include "es_rust_gl.h"
#include "math/Transform4x4f.h"
#include "utils/RustText.h"

using Utils::RustText::view;

// What the components draw, for es-utils/src/gl. See also RendererGL3Host.cpp and RendererGL3Stats.cpp.
namespace Renderer
{
	namespace
	{
		std::vector<EsGlParameter> toRust(const std::map<std::string, std::string>& parameters)
		{
			std::vector<EsGlParameter> list;
			list.reserve(parameters.size());
			for (const auto& [name, value] : parameters)
				list.push_back({ view(name), view(value) });
			return list;
		}

		const float* numbers(const Transform4x4f& transform)
		{
			return reinterpret_cast<const float*>(&transform);
		}

		EsGlTexture newTexture(const Texture::Type type, const bool linear, const bool repeat, const bool mipmapped, const unsigned int width, const unsigned int height)
		{
			return { type == Texture::ALPHA ? EsGlTextureKind::Alpha : EsGlTextureKind::Color, linear, repeat, mipmapped, { width, height } };
		}
	}   // namespace

	void GL3Renderer::resetCache()
	{
		es_gl_reset(mGl);
	}

	void GL3Renderer::endFrame()
	{
		es_gl_end_frame(mGl);
	}

	void GL3Renderer::startFrame()
	{
		es_gl_start_frame(mGl, isTransparentWindow());
	}

	//////////////////////////////////////////////////////////////////////////

	unsigned int GL3Renderer::createTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return es_gl_texture_create(mGl, newTexture(_type, _linear, _repeat, false, _width, _height), _data);
	}

	unsigned int GL3Renderer::createMipmappedTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return es_gl_texture_create(mGl, newTexture(_type, _linear, _repeat, true, _width, _height), _data);
	}

	void GL3Renderer::destroyTexture(const unsigned int _texture)
	{
		// Without a context, every texture is already gone with it: the static
		// destructors give some back when ES ends.
		es_gl_texture_destroy(mGl, _texture);
	}

	void GL3Renderer::updateTexture(const unsigned int _texture, const Texture::Type _type, const unsigned int _x, const unsigned _y, const unsigned int _width, const unsigned int _height, void* _data)
	{
		const uint32_t place[4] = { _x, _y, _width, _height };
		es_gl_texture_update(mGl, _texture, _type == Texture::ALPHA ? EsGlTextureKind::Alpha : EsGlTextureKind::Color, place, _data);
	}

	void GL3Renderer::bindTexture(const unsigned int _texture)
	{
		es_gl_texture_bind(mGl, _texture);
	}

	size_t GL3Renderer::getTotalMemUsage()
	{
		return es_gl_texture_memory(mGl);
	}

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::setProjection(const Transform4x4f& _projection)
	{
		es_gl_set_projection(mGl, numbers(_projection));
	}

	void GL3Renderer::setMatrix(const Transform4x4f& _matrix)
	{
		es_gl_set_matrix(mGl, numbers(_matrix));
	}

	void GL3Renderer::setViewport(const Rect& _viewport)
	{
		es_gl_set_viewport(mGl, toRust(_viewport));
	}

	void GL3Renderer::setScissor(const Rect& _scissor)
	{
		es_gl_set_scissor(mGl, toRust(_scissor));
	}

	void GL3Renderer::setStencil(const Vertex* _vertices, const unsigned int _numVertices)
	{
		es_gl_set_stencil(mGl, toRust(_vertices, _numVertices));
	}

	void GL3Renderer::disableStencil()
	{
		es_gl_disable_stencil(mGl);
	}

	//////////////////////////////////////////////////////////////////////////

	void GL3Renderer::drawLines(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		es_gl_draw_lines(mGl, toRust(_vertices, _numVertices), { _srcBlendFactor, _dstBlendFactor });
	}

	void GL3Renderer::drawTriangleStrips(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor, bool verticesChanged)
	{
		const EsVertices vertices = toRust(_vertices, _numVertices);
		const EsGlBlend blend = { _srcBlendFactor, _dstBlendFactor };
		const ShaderInfo* custom = vertices.count > 0 ? _vertices->customShader : nullptr;
		if (custom == nullptr || custom->path.empty())
		{
			es_gl_draw_strip(mGl, vertices, blend, verticesChanged, nullptr);
			return;
		}

		const std::vector<EsGlParameter> parameters = toRust(custom->parameters);
		const EsGlShader shader = { view(custom->path), { parameters.data(), parameters.size() } };
		es_gl_draw_strip(mGl, vertices, blend, verticesChanged, &shader);
	}

	void GL3Renderer::drawTriangleFan(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		es_gl_draw_fan(mGl, toRust(_vertices, _numVertices), { _srcBlendFactor, _dstBlendFactor });
	}

	void GL3Renderer::drawSolidRectangle(const float _x, const float _y, const float _w, const float _h, const unsigned int _fillColor, const unsigned int _borderColor, float borderWidth, float cornerRadius)
	{
		const float place[4] = { _x, _y, _w, _h };
		const uint32_t colors[2] = { _fillColor, _borderColor };
		es_gl_draw_rectangle(mGl, place, colors, borderWidth, cornerRadius);
	}

	void GL3Renderer::postProcessShader(const std::string& path, const float _x, const float _y, const float _w, const float _h, const std::map<std::string, std::string>& parameters, unsigned int* data)
	{
		const std::vector<EsGlParameter> list = toRust(parameters);
		const float place[4] = { _x, _y, _w, _h };
		const uint32_t texture = es_gl_apply_effect(mGl, view(path), place, { list.data(), list.size() }, data != nullptr);
		if (texture != 0)
			*data = texture;
	}

	bool GL3Renderer::shaderSupportsCornerSize(const std::string& shader)
	{
		return es_gl_shader_knows_corners(mGl, view(shader));
	}
}   // namespace Renderer
