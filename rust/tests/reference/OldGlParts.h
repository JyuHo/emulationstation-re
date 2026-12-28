#pragma once
// What the old drawing code (OldGl.h) used: the small types of ES, and what was in Rust before it, as the C++ code that
// es-utils/src/quads.rs and shaders.rs had replaced.

#include "es_rust.h"
#include "es_rust_gl.h"

#define GL_GLEXT_PROTOTYPES 1
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "OldShaders.h"

struct EsCorner
{
	float place[4];
	uint32_t color;
};
struct EsCorners
{
	const EsCorner* items;
	size_t count;
};
enum class EsQuadTexture : uint8_t
{
	None,
	Missing,
	Alpha,
	Color
};
struct EsQuads
{
	size_t count, step, offset;
};
struct EsStream
{
	size_t capacity, used;
};

inline bool isDegenerateQuadStrip(const EsVertices& strip)
{
	const auto same = [](const EsVertex& a, const EsVertex& b)
	{ return a.place[0] == b.place[0] && a.place[1] == b.place[1]; };
	for (size_t i = 0; i + 5 < strip.count; i += 6)
	{
		if (!same(strip.items[i], strip.items[i + 1]) || !same(strip.items[i + 4], strip.items[i + 5]))
			return false;
	}
	return strip.count > 0 && strip.count % 6 == 0;
}

inline EsQuads es_quads_waiting(EsVertices strip, EsQuadTexture texture)
{
	const EsVertex& first = strip.items[0];
	if (texture == EsQuadTexture::Missing ||
	    (texture == EsQuadTexture::Alpha && first.shader != nullptr) ||
	    (texture == EsQuadTexture::Color && (first.shader != nullptr || first.saturation != 1.0f || first.cornerRadius != 0.0f)))
		return { 0, 0, 0 };
	if (strip.count == 4)
		return { 1, 4, 0 };
	if (isDegenerateQuadStrip(strip))
		return { strip.count / 6, 6, 1 };
	return { 0, 0, 0 };
}

inline void es_quads_put(const float* m, EsVertices vertices, EsQuads quads, EsCorner* out)
{
	const float m0 = m[0], m1 = m[1], m4 = m[4], m5 = m[5], m12 = m[12], m13 = m[13];
	for (size_t quad = 0; quad < quads.count; ++quad)
	{
		const EsVertex* src = vertices.items + quad * quads.step + quads.offset;
		for (size_t i = 0; i < 4; ++i)
		{
			const float x = src[i].place[0];
			const float y = src[i].place[1];
			*out++ = { { m0 * x + m4 * y + m12, m1 * x + m5 * y + m13, src[i].place[2], src[i].place[3] }, src[i].color };
		}
	}
}

inline void es_quads_triangles(EsCorners corners, EsCorner* out)
{
	for (size_t quad = 0; quad < corners.count / 4; ++quad, out += 6)
	{
		const EsCorner* src = corners.items + quad * 4;
		out[0] = src[0];
		out[1] = src[1];
		out[2] = src[2];
		out[3] = src[2];
		out[4] = src[1];
		out[5] = src[3];
	}
}

inline void es_quads_indices(uint16_t count, uint16_t* out)
{
	for (int quad = 0; quad < count; ++quad, out += 6)
	{
		const uint16_t base = static_cast<uint16_t>(quad * 4);
		out[0] = base + 0;
		out[1] = base + 1;
		out[2] = base + 2;
		out[3] = base + 2;
		out[4] = base + 1;
		out[5] = base + 3;
	}
}

inline void es_corners_pack(EsVertices vertices, EsCorner* out)
{
	for (size_t i = 0; i < vertices.count; ++i)
	{
		const EsVertex& v = vertices.items[i];
		out[i] = { { v.place[0], v.place[1], v.place[2], v.place[3] }, v.color };
	}
}

inline void es_corners_size(EsVertices vertices, float (*size)[2])
{
	const EsVertex& first = vertices.items[0];
	const EsVertex& last = vertices.items[vertices.count - 1];
	(*size)[0] = last.place[0];
	(*size)[1] = last.place[1];
	if (vertices.count == 4)
	{
		(*size)[0] -= first.place[0];
		(*size)[1] -= first.place[1];
	}
	if (last.place[3] == 1 && first.place[3] == 0)
		(*size)[1] = -(*size)[1];
}

inline size_t es_stream_reserve(EsStream* stream, size_t vertexCount, bool* isNew)
{
	const size_t STREAM_RING_VERTICES = 65536;
	size_t first = (stream->used + 3) & ~static_cast<size_t>(3);
	*isNew = vertexCount > STREAM_RING_VERTICES || stream->capacity < STREAM_RING_VERTICES || first + vertexCount > stream->capacity;
	if (*isNew)
	{
		stream->capacity = std::max(vertexCount, STREAM_RING_VERTICES);
		first = 0;
	}
	stream->used = first + vertexCount;
	return first;
}

inline bool es_effect_area(const float (*place)[4], float smaller, EsEffectArea* area)
{
	return OldShaders::area(*place, smaller, *area);
}

inline float es_effect_smaller_for_blur(EsText blur)
{
	return OldShaders::blur(std::string(reinterpret_cast<const char*>(blur.data), blur.length));
}

inline void es_effect_corners(const EsEffectArea* area, bool isTurned, float (*corners)[4][4])
{
	OldShaders::corners(*area, isTurned, *corners);
}

inline void es_shader_four_numbers(EsText value, float (*numbers)[4])
{
	const auto four = OldShaders::fourNumbers(std::string(reinterpret_cast<const char*>(value.data), value.length));
	std::copy(four.begin(), four.end(), *numbers);
}

inline void es_shader_code(EsText file, EsText part, EsText version, void* out, EsAppend append)
{
	const auto text = [](EsText value)
	{ return std::string(reinterpret_cast<const char*>(value.data), value.length); };
	const std::string code = OldShaders::appendVersionAndType(text(file), text(part), text(version));
	append(out, reinterpret_cast<const uint8_t*>(code.data()), code.size());
}

inline void es_shader_preset(EsText file, void* out, EsAppend addShader, void (*addParameter)(void* out, EsText name, EsText value))
{
	const auto preset = OldShaders::preset(std::string(reinterpret_cast<const char*>(file.data), file.length));
	for (const std::string& shader : preset.shaders)
		addShader(out, reinterpret_cast<const uint8_t*>(shader.data()), shader.size());
	for (const auto& [name, value] : preset.parameters)
		addParameter(out, OldShaders::view(name), OldShaders::view(value));
}

// What the test gives, to the old code and to the new one
namespace Es
{
	extern std::vector<std::string> log;
	extern EsGlScreen screen;
	bool readResource(const std::string& path, std::string& content);
	std::string resourcePath(const std::string& path);
	std::string readFile(const std::string& path);
	std::string resolve(const std::string& path, const std::string& folder);

	enum Level
	{
		LogError,
		LogWarning,
		LogInfo
	};
	struct Line
	{
		std::ostringstream text;
		explicit Line(Level level) { text << static_cast<int>(level) << ' '; }
		~Line() { log.push_back(text.str()); }
	};
}   // namespace Es
using Es::LogError;
using Es::LogInfo;
using Es::LogWarning;
#define LOG(level) Es::Line(level).text

struct ResourceData
{
	std::shared_ptr<unsigned char> ptr;
	size_t length;
};
struct ResourceManager
{
	static ResourceManager* getInstance()
	{
		static ResourceManager instance;
		return &instance;
	}
	std::string getResourcePath(const std::string& path) const { return Es::resourcePath(path); }
	bool fileExists(const std::string& path) const
	{
		std::string content;
		return Es::readResource(path, content);
	}
	ResourceData getFileData(const std::string& path) const
	{
		std::string content;
		Es::readResource(path, content);
		std::shared_ptr<unsigned char> data(new unsigned char[content.size() + 1], std::default_delete<unsigned char[]>());
		memcpy(data.get(), content.data(), content.size());
		return { data, content.size() };
	}
};

namespace Utils
{
	namespace RustText
	{
		inline EsText view(const std::string& text) { return OldShaders::view(text); }
		inline std::string text(EsText text) { return std::string(reinterpret_cast<const char*>(text.data), text.length); }
		inline void append(void* out, const uint8_t* data, size_t length) { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); }
	}   // namespace RustText
	namespace String
	{
		inline std::string toLower(std::string text)
		{
			for (char& letter : text)
				letter = letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter;
			return text;
		}
		inline int toInteger(const std::string& text) { return es_text_to_integer(RustText::view(text)); }
		inline float toFloat(const std::string& text) { return es_text_to_float(RustText::view(text)); }
		inline bool toBoolean(const std::string& string)
		{
			char first = string[0];
			return (first == '1' || first == 't' || first == 'T' || first == 'y' || first == 'Y');
		}
	}   // namespace String
	namespace FileSystem
	{
		inline std::string getExtension(const std::string& path)
		{
			const size_t dot = path.rfind('.');
			return dot == std::string::npos ? "" : path.substr(dot);
		}
		inline std::string getParent(const std::string& path) { return path.substr(0, path.rfind('/')); }
		inline std::string readAllText(const std::string& path) { return Es::readFile(path); }
		inline std::string resolveRelativePath(const std::string& path, const std::string& folder, bool) { return Es::resolve(path, folder); }
	}   // namespace FileSystem
}   // namespace Utils

class Vector2f
{
  public:
	Vector2f()
	    : mX(0), mY(0) {}
	Vector2f(const float x, const float y)
	    : mX(x), mY(y) {}
	bool operator==(const Vector2f& other) const { return mX == other.mX && mY == other.mY; }
	float x() const { return mX; }
	float y() const { return mY; }
	static Vector2f Zero() { return { 0, 0 }; }
	void round()
	{
		mX = (float)(int)(mX + 0.5f);
		mY = (float)(int)(mY + 0.5f);
	}
	static Vector2f parseString(const std::string& _input)
	{
		using Utils::String::toFloat;
		size_t divider = _input.find(' ');
		if (divider != std::string::npos)
			return Vector2f(toFloat(_input.substr(0, divider)), toFloat(_input.substr(divider)));
		return Vector2f(toFloat(_input), toFloat(_input));
	}

  private:
	float mX, mY;
};

struct Transform4x4f
{
	float numbers[16];

	static Transform4x4f Identity() { return { { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } }; }
	Transform4x4f operator*(const Transform4x4f& other) const
	{
		Transform4x4f result;
		es_transform_after(numbers, other.numbers, result.numbers);
		return result;
	}
};

namespace Renderer
{
	namespace Blend
	{
		enum Factor
		{
			ZERO,
			ONE,
			SRC_COLOR,
			ONE_MINUS_SRC_COLOR,
			SRC_ALPHA,
			ONE_MINUS_SRC_ALPHA,
			DST_COLOR,
			ONE_MINUS_DST_COLOR,
			DST_ALPHA,
			ONE_MINUS_DST_ALPHA
		};
	}
	namespace Texture
	{
		enum Type
		{
			RGBA,
			ALPHA
		};
	}
	struct Rect
	{
		int x = 0, y = 0, w = 0, h = 0;
		Rect() {}
		Rect(int x, int y, int w, int h)
		    : x(x), y(y), w(w), h(h) {}
	};
	struct ShaderInfo
	{
		std::string path;
		std::map<std::string, std::string> parameters;
	};
	struct RenderStats
	{
		uint64_t quads, draws, singleQuadDraws, indexedDraws, pboUploads;
	};
	struct Vertex
	{
		Vector2f pos;
		Vector2f tex;
		unsigned int col = 0;
		float saturation = 1.0f;
		float cornerRadius = 0.0f;
		ShaderInfo* customShader = nullptr;

		Vertex() {}
		Vertex(const Vector2f& pos, const Vector2f& tex, unsigned int col)
		    : pos(pos), tex(tex), col(col) {}
	};
	struct GpuVertex
	{
		float x, y, u, v;
		unsigned int col;
	};

	inline EsVertices toRust(const Vertex* vertices, size_t count) { return { reinterpret_cast<const EsVertex*>(vertices), count }; }

	inline int getWindowHeight() { return Es::screen.windowHeight; }
	inline int getScreenWidth() { return Es::screen.width; }
	inline int getScreenHeight() { return Es::screen.height; }
	inline int getScreenRotate() { return Es::screen.turns; }
	inline int getCurrentFrame() { return Es::screen.frame; }
	inline unsigned int convertColor(unsigned int c) { return ((c & 0xFF000000) >> 24) | ((c & 0x00FF0000) >> 8) | ((c & 0x0000FF00) << 8) | ((c & 0x000000FF) << 24); }

	extern bool transparentWindow;
	inline bool isTransparentWindow() { return transparentWindow; }

	void drawRect(float x, float y, float w, float h, unsigned int color);
	inline std::vector<Vertex> createRoundRect(float x, float y, float width, float height, float radius, unsigned int color)
	{
		struct Points
		{
			unsigned int color;
			std::vector<Vertex> vertices;
		} points = { convertColor(color), {} };
		const float place[4] = { x, y, width, height };
		es_round_rect(place, radius, &points, [](void* out, float px, float py)
		    {
			auto* list = static_cast<Points*>(out);
			list->vertices.emplace_back(Vector2f(px, py), Vector2f::Zero(), list->color); });
		return points.vertices;
	}
}   // namespace Renderer
