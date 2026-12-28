#include "OldFrames.h"

#include "OldDisplay.h"
#include "OldFrameProbe.h"
#include "OldRoundRect.h"

#include <vector>

using namespace OldFrameProbe;

namespace OldFrames
{
	Card* card = nullptr;

	namespace
	{
		enum ProbeOp : uint32_t
		{
			BindTexture = 1,
			Lines,
			Strips,
			Fan,
			Rectangle,
			Projection,
			Matrix,
			Viewport,
			Scissor,
			Stencil,
			NoStencil
		};

		OldDisplay::Window window;

		uint32_t convertColor(uint32_t color)
		{
			return ((color & 0xFF000000) >> 24) | ((color & 0x00FF0000) >> 8) | ((color & 0x0000FF00) << 8) | ((color & 0x000000FF) << 24);
		}

		void hashCorners(EsVertices vertices)
		{
			hashVertices(vertices.items, static_cast<unsigned int>(vertices.count));
			for (size_t i = 0; i < vertices.count; ++i)
			{
				// A custom shader gets the frame counter as a uniform: it can change every frame.
				if (vertices.items[i].shader != nullptr)
					probeDirty = true;
			}
		}

		void hashMatrix(const float* matrix)
		{
			for (int i = 0; i < 16; ++i)
				hashFloat(matrix[i]);
		}

		void hashRect(ProbeOp op, const OldGeometry::Rect& rect)
		{
			hashOp(op, (uint64_t(uint32_t(rect.x)) << 32) | uint32_t(rect.y), (uint64_t(uint32_t(rect.w)) << 32) | uint32_t(rect.h));
		}

		EsRect toRust(const OldGeometry::Rect& rect)
		{
			return { rect.x, rect.y, rect.w, rect.h };
		}

		void setViewport(const OldGeometry::Rect& viewport)
		{
			if (probing)
				hashRect(Viewport, viewport);
			else
				card->setViewport(toRust(viewport));
		}

		void setScissor(const OldGeometry::Rect& scissor)
		{
			if (probing)
				hashRect(Scissor, scissor);
			else
				card->setScissor(toRust(scissor));
		}

		std::vector<EsVertex> createRoundRect(const float place[4], float radius, uint32_t color)
		{
			std::vector<EsVertex> vertices;
			for (const auto& [x, y] : OldRoundRect::points(place[0], place[1], place[2], place[3], radius))
				vertices.push_back({ { x, y, 0.0f, 0.0f }, convertColor(color), 1.0f, 0.0f, nullptr });
			return vertices;
		}
	}   // namespace

	bool begin(bool hasChanged, int frame)
	{
		return beginFrameProbe(hasChanged, frame);
	}

	bool end(bool hasChanged)
	{
		return endFrameProbe(hasChanged);
	}

	bool isProbing()
	{
		return probing;
	}

	void show(int frame)
	{
		presentedFrame = frame;
	}

	void setScreen(const EsScreen& screen)
	{
		using namespace OldGeometry;
		window.windowWidth = windowWidth = screen.window_width;
		window.windowHeight = windowHeight = screen.window_height;
		window.screenWidth = screenWidth = screen.width;
		window.screenHeight = screenHeight = screen.height;
		window.screenOffsetX = screenOffsetX = screen.offset_x;
		window.screenOffsetY = screenOffsetY = screen.offset_y;
		window.screenRotate = screenRotate = screen.turns;
		window.screenMargin = screenMargin = Vector2i(screen.margin_x, screen.margin_y);
	}

	void updateProjection()
	{
		OldGeometry::Rect viewport(0, 0, 0, 0);
		auto projection = OldGeometry::Transform4x4f::Identity();
		window.updateProjection(viewport, projection);
		setViewport(viewport);
		const float* matrix = &projection.r0().x();
		if (probing)
		{
			hashOp(Projection);
			hashMatrix(matrix);
			return;
		}
		card->setProjection(matrix);
	}

	void updateMargins()
	{
		setViewport(window.viewportOfMargin());
	}

	void pushClip(EsRect part)
	{
		using namespace OldGeometry;
		Rect box = clip(part.x, part.y, part.width, part.height);
		clipStack.push(box);
		nativeClipStack.push(Rect(part.x, part.y, part.width, part.height));

		if (screenMargin.x() != 0 && screenMargin.y() != 0)
			box = screenToviewport(box);

		setScissor(box);
	}

	bool popClip()
	{
		using namespace OldGeometry;
		if (clipStack.empty())
			return false;

		clipStack.pop();
		nativeClipStack.pop();

		if (clipStack.empty())
		{
			setScissor(Rect(0, 0, 0, 0));
			return true;
		}

		Rect box = clipStack.top();
		if (screenMargin.x() != 0 && screenMargin.y() != 0)
			box = screenToviewport(box);
		setScissor(box);
		return true;
	}

	bool isVisible(const float place[4])
	{
		return OldGeometry::isVisibleOnScreen(place[0], place[1], place[2], place[3]);
	}

	void bindTexture(uint32_t texture)
	{
		if (probing)
		{
			hashOp(BindTexture, texture);
			return;
		}

		card->bindTexture(texture);
	}

	void drawLines(EsVertices vertices, EsGlBlend blend)
	{
		if (probing)
		{
			hashOp(Lines, blend.source, blend.destination);
			hashCorners(vertices);
			return;
		}

		card->drawLines(vertices, blend);
	}

	void drawStrip(EsVertices vertices, EsGlBlend blend, bool hasChanged)
	{
		if (probing)
		{
			hashOp(Strips, blend.source, blend.destination);
			hashCorners(vertices);
			return;
		}

		card->drawStrip(vertices, blend, hasChanged);
	}

	void drawFan(EsVertices vertices, EsGlBlend blend)
	{
		if (probing)
		{
			hashOp(Fan, blend.source, blend.destination);
			hashCorners(vertices);
			return;
		}

		card->drawFan(vertices, blend);
	}

	void drawRectangle(const float place[4], const uint32_t colors[2], float border, float radius)
	{
		if (probing)
		{
			hashOp(Rectangle, colors[0], colors[1]);
			for (const float value : { place[0], place[1], place[2], place[3], border, radius })
				hashFloat(value);
			return;
		}

		card->drawRectangle(place, colors, border, radius);
	}

	void drawRect(const float place[4], const uint32_t colors[2], bool isHorizontal, EsGlBlend blend)
	{
		const float x = place[0], y = place[1], w = place[2], h = place[3];
		const uint32_t color = convertColor(colors[0]);
		const uint32_t colorEnd = convertColor(colors[1]);
		const EsVertex vertices[4] = {
			{ { x, y, 0.0f, 0.0f }, color, 1.0f, 0.0f, nullptr },
			{ { x, y + h, 0.0f, 0.0f }, isHorizontal ? colorEnd : color, 1.0f, 0.0f, nullptr },
			{ { x + w, y, 0.0f, 0.0f }, isHorizontal ? color : colorEnd, 1.0f, 0.0f, nullptr },
			{ { x + w, y + h, 0.0f, 0.0f }, colorEnd, 1.0f, 0.0f, nullptr }
		};

		bindTexture(0);
		drawStrip({ vertices, 4 }, blend, true);
	}

	void drawRoundRect(const float place[4], float radius, uint32_t color, EsGlBlend blend)
	{
		bindTexture(0);
		const std::vector<EsVertex> vertices = createRoundRect(place, radius, color);
		drawFan({ vertices.data(), vertices.size() }, blend);
	}

	void enableRoundCornerStencil(const float place[4], float radius)
	{
		const std::vector<EsVertex> vertices = createRoundRect(place, radius, 0xFFFFFFFF);
		if (probing)
		{
			hashOp(Stencil);
			hashCorners({ vertices.data(), vertices.size() });
			return;
		}

		card->setStencil({ vertices.data(), vertices.size() });
	}

	void disableStencil()
	{
		if (probing)
		{
			hashOp(NoStencil);
			return;
		}

		card->disableStencil();
	}

	void setMatrix(const float matrix[16])
	{
		if (probing)
		{
			hashOp(Matrix);
			hashMatrix(matrix);
			return;
		}

		card->setMatrix(matrix);
	}

	uint32_t applyEffect()
	{
		if (probing)
		{
			probeDirty = true;
			return 0;
		}

		return card->applyEffect();
	}
}   // namespace OldFrames
