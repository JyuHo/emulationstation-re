#pragma once
#ifndef ES_CORE_RENDERER_RENDERER_H
#define ES_CORE_RENDERER_RENDERER_H

// What the frontend draws goes through this namespace, to the drawing in Rust
// (es-utils/src/gl). It also has the screen geometry, the clip stack, the frame
// probes used for on-demand rendering and the shader and screenshot hooks. The
// structures below describe the vertices, blend factors and statistics.

#include <vector>
#include <map>
#include <cstring>
#include <cstdint>
#include <string>
#include "math/Vector2f.h"
#include "math/Vector3f.h"

class Transform4x4f;
class Vector2i;
struct SDL_Window;

namespace Renderer
{
	namespace Blend
	{
		enum Factor
		{
			ZERO = 0,
			ONE = 1,
			SRC_COLOR = 2,
			ONE_MINUS_SRC_COLOR = 3,
			SRC_ALPHA = 4,
			ONE_MINUS_SRC_ALPHA = 5,
			DST_COLOR = 6,
			ONE_MINUS_DST_COLOR = 7,
			DST_ALPHA = 8,
			ONE_MINUS_DST_ALPHA = 9

		};   // Factor

	}   // namespace Blend

	namespace Texture
	{
		enum Type
		{
			RGBA = 0,
			ALPHA = 1

		};   // Type

	}   // namespace Texture

	struct Rect
	{
		Rect()
		    : x(0), y(0), w(0), h(0) {}
		Rect(const int _x, const int _y, const int _w, const int _h)
		    : x(_x), y(_y), w(_w), h(_h) {}

		int x;
		int y;
		int w;
		int h;

		inline bool contains(int px, int py)
		{
			return px >= x && px <= x + w && py >= y && py <= y + h;
		};

	};   // Rect

	struct ShaderInfo
	{
		std::string path;
		std::map<std::string, std::string> parameters;
	};

	struct RenderStats
	{
		uint64_t quads = 0;
		uint64_t draws = 0;
		uint64_t singleQuadDraws = 0;
		uint64_t indexedDraws = 0;
		uint64_t pboUploads = 0;
	};

	struct Vertex
	{
		Vertex()
		    : col(0), saturation(1.0f), cornerRadius(0.0f), customShader(nullptr)
		{
		}

		Vertex(const Vector2f& _pos, const Vector2f& _tex, const unsigned int _col)
		    : pos(_pos), tex(_tex), col(_col), saturation(1.0f), cornerRadius(0.0f), customShader(nullptr)
		{
		}

		Vector2f pos;
		Vector2f tex;
		unsigned int col;

		float saturation;
		float cornerRadius;
		ShaderInfo* customShader;

	};   // Vertex

	class ScreenSettings
	{
	  public:
		static bool isSmallScreen();
		static bool fullScreenMenus();
		static float fontScale();
		static float menuFontScale();
	};

	bool init();
	void deinit();
	void pushClipRect(const Vector2i& _pos, const Vector2i& _size);
	void pushClipRect(int x, int y, int w, int h);
	void pushClipRect(Rect rect);
	void popClipRect();
	void drawRect(const float _x, const float _y, const float _w, const float _h, const unsigned int _color, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);
	void drawRect(const float _x, const float _y, const float _w, const float _h, const unsigned int _color, const unsigned int _colorEnd, bool horizontalGradient = false, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);

	SDL_Window* getSDLWindow();
	int getScreenWidth();
	int getScreenHeight();
	int getScreenRotate();
	float getScreenProportion();
	std::string getAspectRatio();
	bool isVerticalScreen();

	void setWindowResizable(bool resizable);
	bool onScreenSizeChanged(int width, int height);

	Vector2i physicalScreenToRotatedScreen(int x, int y);

	// API specific
	inline static unsigned int convertColor(const unsigned int _color)
	{
		return ((_color & 0xFF000000) >> 24) | ((_color & 0x00FF0000) >> 8) | ((_color & 0x0000FF00) << 8) | ((_color & 0x000000FF) << 24);
	}
	// convertColor

	void resetCache();
	unsigned int createTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data);
	unsigned int createMipmappedTexture(const Texture::Type _type, const bool _linear, const bool _repeat, const unsigned int _width, const unsigned int _height, void* _data);
	void destroyTexture(const unsigned int _texture);
	void updateTexture(const unsigned int _texture, const Texture::Type _type, const unsigned int _x, const unsigned _y, const unsigned int _width, const unsigned int _height, void* _data);
	void bindTexture(const unsigned int _texture);
	void drawLines(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);
	void drawTriangleStrips(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA, bool verticesChanged = true);
	void drawSolidRectangle(const float _x, const float _y, const float _w, const float _h, const unsigned int _fillColor, const unsigned int _borderColor, float borderWidth = 1, float cornerRadius = 0);
	void setMatrix(const Transform4x4f& _matrix);
	void setSwapInterval();
	void swapBuffers();

	void resetRenderStats();
	RenderStats getRenderStats();
	bool saveScreenShot(const std::string& path);
	bool isFrameProbeActive();

	void postProcessShader(const std::string& path, const float _x, const float _y, const float _w, const float _h, const std::map<std::string, std::string>& parameters, unsigned int* data = nullptr);

	bool shaderSupportsCornerSize(const std::string& shader);

	std::string getDriverName();
	std::vector<std::pair<std::string, std::string>> getDriverInformation();

	bool isVisibleOnScreen(float x, float y, float w, float h);
	inline bool isVisibleOnScreen(const Rect& rect)
	{
		return isVisibleOnScreen(rect.x, rect.y, rect.w, rect.h);
	}
	bool isSmallScreen();
	unsigned int mixColors(unsigned int first, unsigned int second, float percent);

	void drawRoundRect(float x, float y, float w, float h, float radius, unsigned int color, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);
	void enableRoundCornerStencil(float x, float y, float size_x, float size_y, float radius);

	void drawTriangleFan(const Vertex* _vertices, const unsigned int _numVertices, const Blend::Factor _srcBlendFactor = Blend::SRC_ALPHA, const Blend::Factor _dstBlendFactor = Blend::ONE_MINUS_SRC_ALPHA);

	void disableStencil();

	Rect getScreenRect(const Transform4x4f& transform, const Vector3f& size, bool viewPort = false);
	Rect getScreenRect(const Transform4x4f& transform, const Vector2f& size, bool viewPort = false);

	void activateWindow();
	void toggleFullScreen();   // desktop fullscreen <-> window (Alt+Enter)

	// The control center renders the ES window as an overlay over a running game: the areas
	// the card does not cover must be transparent for the compositor.
	void setTransparentWindow(bool transparent);
	bool isTransparentWindow();

	Vector2i setScreenMargin(int marginX, int marginY);

	// Render on demand: run the frame once between beginFrameProbe() and endFrameProbe()
	// without touching the GPU. endFrameProbe() tells whether it differs from the frame on
	// screen; render it for real only then, and call markFramePresented() after the swap.
	bool beginFrameProbe();
	bool endFrameProbe();
	void markFramePresented();
	// Force the next frame to be drawn (window exposed, resized...).
	void invalidateFrame();

}   // namespace Renderer

#endif   // ES_CORE_RENDERER_RENDERER_H
