#include "renderers/Renderer.h"
#include "es_rust.h"
#include "renderers/RendererInternal.h"
#include "renderers/RendererRust.h"

#include "Log.h"
#include "math/Transform4x4f.h"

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
		const EsScreen screen = screenGeometry();
		const EsRect parent = clipStack.empty() ? EsRect() : toRust(clipStack.top());
		const Rect box = fromRust(es_screen_clip(&screen, { x, y, w, h }, clipStack.empty() ? nullptr : &parent));

		clipStack.push(box);
		nativeClipStack.push(Rect(x, y, w, h));

		setScissor(screenToviewport(box));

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
			setScissor(screenToviewport(clipStack.top()));
		}

	}   // popClipRect

	bool isClippingEnabled()
	{
		return !clipStack.empty();
	}

	bool rectOverlap(Rect& A, Rect& B)
	{
		const EsRect a = toRust(A);
		const EsRect b = toRust(B);
		return es_rect_overlaps(&a, &b);
	}

	bool isVisibleOnScreen(float x, float y, float w, float h)
	{
		const EsScreen screen = screenGeometry();
		const EsRect clip = nativeClipStack.empty() ? EsRect() : toRust(nativeClipStack.top());
		const float place[4] = { x, y, w, h };
		return es_screen_shows(&screen, place, nativeClipStack.empty() ? nullptr : &clip);
	}

	unsigned int mixColors(unsigned int first, unsigned int second, float percent)
	{
		return es_color_mix(first, second, percent);
	}

	std::vector<Vertex> createRoundRect(float x, float y, float width, float height, float radius, unsigned int color)
	{
		struct Points
		{
			unsigned int color;
			std::vector<Vertex> vertices;
		};

		Points points = { convertColor(color), {} };
		const float place[4] = { x, y, width, height };
		es_round_rect(place, radius, &points, [](void* out, float px, float py)
		    {
			auto* list = static_cast<Points*>(out);
			list->vertices.emplace_back(Vector2f(px, py), Vector2f::Zero(), list->color); });

		return points.vertices;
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
