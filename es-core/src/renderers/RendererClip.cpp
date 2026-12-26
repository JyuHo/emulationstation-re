#include "renderers/Renderer.h"
#include "renderers/RendererInternal.h"

#include "Log.h"
#include "math/Transform4x4f.h"

#include <algorithm>
#include <stack>
#include <vector>

namespace Renderer
{
	using namespace Internal;

	// Clipping and geometry helpers: the clip stacks keep the logical and native
	// rectangles in sync while components nest their clip rects. Visibility tests
	// use those stacks, and the round-corner helpers build the stencil geometry
	// shared by the nine-patch and rectangle drawing paths.

	static std::stack<Rect> clipStack;         // NOLINT
	static std::stack<Rect> nativeClipStack;   // NOLINT

	void pushClipRect(const Vector2i& _pos, const Vector2i& _size)
	{
		pushClipRect(_pos.x(), _pos.y(), _size.x(), _size.y());
	}

	void pushClipRect(Rect rect)
	{
		pushClipRect(rect.x, rect.y, rect.w, rect.h);
	}

	void pushClipRect(int x, int y, int w, int h)
	{
		Rect box(x, y, w, h);

		if (box.w == 0)
			box.w = screenWidth - box.x;
		if (box.h == 0)
			box.h = screenHeight - box.y;

		switch (screenRotate)   // NOLINT
		{
		case 0:
		{
			box = Rect(screenOffsetX + box.x, screenOffsetY + box.y, box.w, box.h);
		}
		break;
		case 1:
		{
			box = Rect(windowWidth - screenOffsetY - box.y - box.h, screenOffsetX + box.x, box.h, box.w);
		}
		break;
		case 2:
		{
			box = Rect(windowWidth - screenOffsetX - box.x - box.w, windowHeight - screenOffsetY - box.y - box.h, box.w, box.h);
		}
		break;
		case 3:
		{
			box = Rect(screenOffsetY + box.y, windowHeight - screenOffsetX - box.x - box.w, box.h, box.w);
		}
		break;
		}

		// make sure the box fits within clipStack.top(), and clip further accordingly
		if (clipStack.size())
		{
			const Rect& top = clipStack.top();
			if (top.x > box.x)
			{
				box.w += (box.x - top.x);
				box.x = top.x;
			}
			if (top.y > box.y)
			{
				box.h += (box.y - top.y);
				box.y = top.y;
			}
			if ((top.x + top.w) < (box.x + box.w))
				box.w = (top.x + top.w) - box.x;
			if ((top.y + top.h) < (box.y + box.h))
				box.h = (top.y + top.h) - box.y;
		}

		if (box.w < 0)
			box.w = 0;
		if (box.h < 0)
			box.h = 0;

		clipStack.push(box);
		nativeClipStack.push(Rect(x, y, w, h));

		if (screenMargin.x() != 0 && screenMargin.y() != 0)
			box = screenToviewport(box);

		setScissor(box);

	}   // pushClipRect

	void popClipRect()
	{
		if (clipStack.empty())
		{
			LOG(LogError) << "Tried to popClipRect while the stack was empty!";
			return;
		}

		clipStack.pop();
		nativeClipStack.pop();

		if (clipStack.empty())
		{
			static Rect EmptyRect = Rect(0, 0, 0, 0);
			setScissor(EmptyRect);
		}
		else
		{
			Rect box = clipStack.top();

			if (screenMargin.x() != 0 && screenMargin.y() != 0)
				box = screenToviewport(box);

			setScissor(box);
		}

	}   // popClipRect

	bool isClippingEnabled()
	{
		return !clipStack.empty();
	}

	inline bool valueInRange(int value, int min, int max)
	{
		return (value >= min) && (value <= max);
	}

	bool rectOverlap(Rect& A, Rect& B)
	{
		bool xOverlap = valueInRange(A.x, B.x, B.x + B.w) ||
		    valueInRange(B.x, A.x, A.x + A.w);

		bool yOverlap = valueInRange(A.y, B.y, B.y + B.h) ||
		    valueInRange(B.y, A.y, A.y + A.h);

		return xOverlap && yOverlap;
	}

	bool isVisibleOnScreen(float x, float y, float w, float h)
	{
		Rect screen = Rect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight());

		if (w > 0 && x + w <= 0)
			return false;

		if (h > 0 && y + h <= 0)
			return false;

		if (x == screen.w || y == screen.h)
			return false;

		Rect box = Rect(x, y, w, h);

		if (!rectOverlap(box, screen))
			return false;

		if (clipStack.empty())
			return true;

		if (nativeClipStack.empty())
		{
			LOG(LogDebug) << "Renderer::isVisibleOnScreen used without any clip stack!";
			return true;
		}

		return rectOverlap(nativeClipStack.top(), box);
	}

	unsigned int mixColors(unsigned int first, unsigned int second, float percent)
	{
		unsigned char alpha0 = (first >> 24) & 0xFF;   // NOLINT
		unsigned char blue0 = (first >> 16) & 0xFF;    // NOLINT
		unsigned char green0 = (first >> 8) & 0xFF;    // NOLINT
		unsigned char red0 = first & 0xFF;             // NOLINT

		unsigned char alpha1 = (second >> 24) & 0xFF;   // NOLINT
		unsigned char blue1 = (second >> 16) & 0xFF;    // NOLINT
		unsigned char green1 = (second >> 8) & 0xFF;    // NOLINT
		unsigned char red1 = second & 0xFF;             // NOLINT

		// The "bump" easing goes past the last value
		auto mix = [percent](unsigned char from, unsigned char to)
		{ return (unsigned char)std::clamp(from * (1.0 - percent) + to * percent, 0.0, 255.0); };

		unsigned char alpha = mix(alpha0, alpha1);
		unsigned char blue = mix(blue0, blue1);
		unsigned char green = mix(green0, green1);
		unsigned char red = mix(red0, red1);

		return (alpha << 24) | (blue << 16) | (green << 8) | red;   // NOLINT
	}

#define ROUNDING_PIECES 8.0f

	static void addRoundCorner(float x, float y, double sa, double arc, float r, unsigned int color, float pieces, std::vector<Vertex>& vertex)
	{
		// centre of the arc, for clockwise sense
		float cent_x = x + r * Math::cosf(sa + ES_PI / 2.0f);
		float cent_y = y + r * Math::sinf(sa + ES_PI / 2.0f);

		// build up piecemeal including end of the arc
		int n = ceil(pieces * arc / ES_PI * 2.0f);

		float step = arc / (float)n;

		Vertex vx;
		vx.tex = Vector2f::Zero();
		vx.col = color;

		for (int i = 0; i <= n; i++)
		{
			float ang = (float)(sa + (double)step * i);

			// compute the next point
			float next_x = cent_x + r * Math::sinf(ang);
			float next_y = cent_y - r * Math::cosf(ang);

			vx.pos[0] = next_x;
			vx.pos[1] = next_y;
			vertex.push_back(vx);
		}
	}

	std::vector<Vertex> createRoundRect(float x, float y, float width, float height, float radius, unsigned int color)
	{
		auto finalColor = convertColor(color);
		float pieces = Math::min(3.0f, Math::max(radius / 3.0f, ROUNDING_PIECES));

		std::vector<Vertex> vertex;
		addRoundCorner(x, y + radius, 3.0f * ES_PI / 2.0f, ES_PI / 2.0f, radius, finalColor, pieces, vertex);
		addRoundCorner(x + width - radius, y, 0.0, ES_PI / 2.0f, radius, finalColor, pieces, vertex);
		addRoundCorner(x + width, y + height - radius, ES_PI / 2.0f, ES_PI / 2.0f, radius, finalColor, pieces, vertex);
		addRoundCorner(x + radius, y + height, ES_PI, ES_PI / 2.0f, radius, finalColor, pieces, vertex);
		return vertex;
	}

	void drawRoundRect(float x, float y, float width, float height, float radius, unsigned int color, const Blend::Factor _srcBlendFactor, const Blend::Factor _dstBlendFactor)
	{
		bindTexture(0);

		std::vector<Vertex> vertex = createRoundRect(x, y, width, height, radius, color);
		drawTriangleFan(vertex.data(), vertex.size(), _srcBlendFactor, _dstBlendFactor);
	}

	void enableRoundCornerStencil(float x, float y, float width, float height, float radius)
	{
		std::vector<Vertex> vertex = createRoundRect(x, y, width, height, radius);
		setStencil(vertex.data(), vertex.size());
	}

	//////////////////////////////////////////////////////////////////////////

}   // namespace Renderer
