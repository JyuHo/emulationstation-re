#include "renderers/Renderer.h"

#include "Log.h"
#include "es_rust_gl.h"
#include "math/Transform4x4f.h"
#include "math/Vector2i.h"
#include "renderers/RendererInternal.h"
#include "renderers/RendererRust.h"
#include "renderers/VertexRust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using Utils::RustText::view;

// What the components draw, for es-utils/src/gl. While a frame is only gone through (beginFrameProbe), nothing of it
// reaches the graphics card.
namespace Renderer
{
	using namespace Internal;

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

		EsGlTextureKind toRust(const Texture::Type type)
		{
			return type == Texture::ALPHA ? EsGlTextureKind::Alpha : EsGlTextureKind::Color;
		}
	}   // namespace

	void resetCache()
	{
		es_gl_reset(drawing());
	}

	//////////////////////////////////////////////////////////////////////////

	unsigned int createTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return es_gl_texture_create(drawing(), { toRust(_type), _linear, _repeat, false, { _width, _height } }, _data);
	}

	unsigned int createMipmappedTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data)
	{
		return es_gl_texture_create(drawing(), { toRust(_type), _linear, _repeat, true, { _width, _height } }, _data);
	}

	void destroyTexture(const unsigned int _texture)
	{
		es_gl_texture_destroy(drawing(), _texture);
	}

	void updateTexture(const unsigned int _texture, const Texture::Type _type, const unsigned int _x, const unsigned _y, const unsigned int _width, const unsigned int _height, void* _data)
	{
		const uint32_t place[4] = { _x, _y, _width, _height };
		es_gl_texture_update(drawing(), _texture, toRust(_type), place, _data);
	}

	void bindTexture(const unsigned int _texture)
	{
		es_gl_texture_bind(drawing(), _texture);
	}

	//////////////////////////////////////////////////////////////////////////

	void setMatrix(const Transform4x4f& _matrix)
	{
		es_gl_set_matrix(drawing(), reinterpret_cast<const float*>(&_matrix));
	}

	void pushClipRect(const Vector2i& _pos, const Vector2i& _size)
	{
		pushClipRect(_pos.x(), _pos.y(), _size.x(), _size.y());
	}

	void pushClipRect(Rect rect)
	{
		es_gl_push_clip(drawing(), toRust(rect), &screen);
	}

	void pushClipRect(int x, int y, int w, int h)
	{
		pushClipRect(Rect(x, y, w, h));
	}

	void popClipRect()
	{
		if (!es_gl_pop_clip(drawing(), &screen))
			LOG(LogError) << "Tried to popClipRect while the stack was empty!";
	}

	bool isVisibleOnScreen(float x, float y, float w, float h)
	{
		const float place[4] = { x, y, w, h };
		return es_gl_shows(drawing(), place, &screen);
	}

	void enableRoundCornerStencil(float x, float y, float width, float height, float radius)
	{
		const float place[4] = { x, y, width, height };
		es_gl_cut_round(drawing(), place, radius);
	}

	void disableStencil()
	{
		es_gl_disable_stencil(drawing());
	}

	//////////////////////////////////////////////////////////////////////////

	void drawRect(const float _x, const float _y, const float _w, const float _h, const unsigned int _color, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		drawRect(_x, _y, _w, _h, _color, _color, true, _srcBlendFactor, _dstBlendFactor);
	}

	void drawRect(const float _x, const float _y, const float _w, const float _h, const unsigned int _color, const unsigned int _colorEnd, bool horizontalGradient, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		const float place[4] = { _x, _y, _w, _h };
		const uint32_t colors[2] = { _color, _colorEnd };
		es_gl_draw_plain(drawing(), place, colors, horizontalGradient, { _srcBlendFactor, _dstBlendFactor });
	}

	void drawRoundRect(float x, float y, float width, float height, float radius, unsigned int color, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		const float place[4] = { x, y, width, height };
		es_gl_draw_round(drawing(), place, radius, color, { _srcBlendFactor, _dstBlendFactor });
	}

	void drawSolidRectangle(const float _x, const float _y, const float _w, const float _h, const unsigned int _fillColor, const unsigned int _borderColor, float borderWidth, float cornerRadius)
	{
		const float place[4] = { _x, _y, _w, _h };
		const uint32_t colors[2] = { _fillColor, _borderColor };
		es_gl_draw_rectangle(drawing(), place, colors, borderWidth, cornerRadius);
	}

	void drawLines(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		es_gl_draw_lines(drawing(), toRust(_vertices, _numVertices), { _srcBlendFactor, _dstBlendFactor });
	}

	void drawTriangleFan(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		es_gl_draw_fan(drawing(), toRust(_vertices, _numVertices), { _srcBlendFactor, _dstBlendFactor });
	}

	void drawTriangleStrips(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor, bool verticesChanged)
	{
		const EsVertices vertices = toRust(_vertices, _numVertices);
		const EsGlBlend blend = { _srcBlendFactor, _dstBlendFactor };
		const ShaderInfo* custom = vertices.count > 0 ? _vertices->customShader : nullptr;
		if (custom == nullptr || custom->path.empty())
		{
			es_gl_draw_strip(drawing(), vertices, blend, verticesChanged, nullptr);
			return;
		}

		const std::vector<EsGlParameter> parameters = toRust(custom->parameters);
		const EsGlShader shader = { view(custom->path), { parameters.data(), parameters.size() } };
		es_gl_draw_strip(drawing(), vertices, blend, verticesChanged, &shader);
	}

	void postProcessShader(const std::string& path, const float _x, const float _y, const float _w, const float _h, const std::map<std::string, std::string>& parameters, unsigned int* data)
	{
		const std::vector<EsGlParameter> list = toRust(parameters);
		const float place[4] = { _x, _y, _w, _h };
		const uint32_t texture = es_gl_apply_effect(drawing(), view(path), place, { list.data(), list.size() }, data != nullptr);
		if (texture != 0)
			*data = texture;
	}

	bool shaderSupportsCornerSize(const std::string& shader)
	{
		return es_gl_shader_knows_corners(drawing(), view(shader));
	}

	unsigned int mixColors(unsigned int first, unsigned int second, float percent)
	{
		return es_color_mix(first, second, percent);
	}
}   // namespace Renderer
