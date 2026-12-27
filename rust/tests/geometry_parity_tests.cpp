// Compares where things are on the screen in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGeometry.h"

#include "es_rust.h"
#include "math/Transform4x4f.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number()
	{
		return below(4) == 0 ? static_cast<float>(below(3) - 1) : static_cast<float>(below(400000) - 200000) / 97.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// 0 and -0 are the same
	void check(const float* old, const float* now, size_t count, const char* what)
	{
		for (size_t i = 0; i < count; ++i)
			check(old[i] == now[i], std::string(what) + " " + std::to_string(i) + ": " + std::to_string(old[i]) + " " + std::to_string(now[i]));
	}

	void check(const OldGeometry::Rect& old, const EsRect& now, const char* what)
	{
		check(old.x == now.x && old.y == now.y && old.w == now.width && old.h == now.height,
		    std::string(what) + ": " + std::to_string(old.x) + " " + std::to_string(old.y) + " " + std::to_string(old.w) + " " + std::to_string(old.h) + ", " +
		        std::to_string(now.x) + " " + std::to_string(now.y) + " " + std::to_string(now.width) + " " + std::to_string(now.height));
	}

	void same(const OldGeometry::Transform4x4f& old, const Transform4x4f& now, const char* what)
	{
		check(&old.r0().x(), &now.r0().x(), 16, what);
	}

	void change(OldGeometry::Transform4x4f& old, Transform4x4f& now)
	{
		const Vector3f by(number(), number(), below(3) == 0 ? number() : 1.0f);
		const float angle = number() / 100.0f;
		switch (below(6))
		{
		case 0:
			return same(old.translate(by), now.translate(by), "translate");
		case 1:
			return same(old.translate(by.x(), by.y()), now.translate(by.x(), by.y()), "translate in 2D");
		case 2:
		{
			const Vector3f scale(by.x() / 1000.0f, by.y() / 1000.0f, 1.0f);
			return same(old.scale(scale), now.scale(scale), "scale");
		}
		case 3:
			return same(old.rotateZ(angle), now.rotateZ(angle), "turn");
		case 4:
			// The old code was wrong for the other axes, that nothing uses
			return same(old.rotate(angle, { 0, 0, 1 }), now.rotate(angle, { 0, 0, 1 }), "turn around Z");
		default:
			return same(old.round(), now.round(), "whole pixels");
		}
	}

	void transforms()
	{
		OldGeometry::Transform4x4f old = OldGeometry::Transform4x4f::Identity();
		Transform4x4f now = Transform4x4f::Identity();
		if (below(3) == 0)
		{
			const auto width = static_cast<float>(1 + below(4000));
			const auto height = static_cast<float>(1 + below(4000));
			same(old.orthoProjection(0, width, height, 0, -1.0f, 1.0f), now.orthoProjection(0, width, height, 0, -1.0f, 1.0f), "projection");
		}

		for (int count = below(5); count > 0; --count)
			change(old, now);

		OldGeometry::Transform4x4f oldOther = OldGeometry::Transform4x4f::Identity();
		Transform4x4f nowOther = Transform4x4f::Identity();
		change(oldOther, nowOther);
		same(old * oldOther, now * nowOther, "product");

		const Vector3f point(number(), number(), number());
		const Vector3f oldPoint = old * point;
		const Vector3f nowPoint = now * point;
		check(&oldPoint.x(), &nowPoint.x(), 3, "point");

		OldGeometry::Transform4x4f oldBack;
		Transform4x4f nowBack;
		same(oldBack.invert(old), nowBack.invert(now), "inverse");

		const Vector2f size(number(), number());
		check(OldGeometry::getScreenRect(old, size), es_rect_of_component(&now.r0().x(), size.x(), size.y()), "component");
	}

	OldGeometry::Rect rect()
	{
		return OldGeometry::Rect(below(2200) - 200, below(1300) - 200, below(4) == 0 ? 0 : below(2000), below(4) == 0 ? 0 : below(1200));
	}

	void screens()
	{
		using namespace OldGeometry;

		windowWidth = 1 + below(2000);
		windowHeight = 1 + below(2000);
		screenRotate = below(5);
		screenWidth = below(2) == 0 ? windowWidth : 1 + below(2000);
		screenHeight = below(2) == 0 ? windowHeight : 1 + below(2000);
		screenOffsetX = below(2) == 0 ? 0 : below(100);
		screenOffsetY = below(2) == 0 ? 0 : below(100);
		screenMargin = Vector2i(1 + below(50), 1 + below(50));
		const EsScreen screen = { windowWidth, windowHeight, screenWidth, screenHeight, screenOffsetX, screenOffsetY, screenMargin.x(), screenMargin.y(), screenRotate };

		clipStack = {};
		nativeClipStack = {};
		for (int count = below(4); count > 0; --count)
		{
			const Rect part = rect();
			const EsRect parent = clipStack.empty() ? EsRect() : EsRect{ clipStack.top().x, clipStack.top().y, clipStack.top().w, clipStack.top().h };
			const EsRect now = es_screen_clip(&screen, { part.x, part.y, part.w, part.h }, clipStack.empty() ? nullptr : &parent);
			const Rect old = OldGeometry::clip(part.x, part.y, part.w, part.h);
			check(old, now, "clip");
			check(screenToviewport(old), es_screen_in_margins(&screen, now), "margins");
			clipStack.push(old);
			nativeClipStack.push(part);
		}

		const Rect place = rect();
		const float decimals = static_cast<float>(below(4)) / 4.0f;
		const float numbers[4] = { static_cast<float>(place.x) + decimals, static_cast<float>(place.y) + decimals, static_cast<float>(place.w) - decimals, static_cast<float>(place.h) - decimals };
		const EsRect clip = nativeClipStack.empty() ? EsRect() : EsRect{ nativeClipStack.top().x, nativeClipStack.top().y, nativeClipStack.top().w, nativeClipStack.top().h };
		check(isVisibleOnScreen(numbers[0], numbers[1], numbers[2], numbers[3]) == es_screen_shows(&screen, numbers, nativeClipStack.empty() ? nullptr : &clip), "visible");

		int x = below(2000);
		int y = below(2000);
		const Vector2i old = physicalScreenToRotatedScreen(x, y);
		es_screen_from_window(&screen, &x, &y);
		check(old.x() == x && old.y() == y, "point of the window");

		if (below(20) == 0)
			screenHeight = 0;
		const std::string shape = Utils::RustText::text(es_screen_shape(screenWidth, screenHeight));
		check(getAspectRatio() == shape, "shape " + shape);
		const float chosen = static_cast<float>(below(60) - 10) / 10.0f;
		check(fontScale(chosen) == es_screen_font_scale(chosen, screenWidth, screenHeight), "font scale");
	}

	void roundRects()
	{
		const float place[4] = { number(), number(), std::fabs(number()), std::fabs(number()) };
		const float radius = static_cast<float>(below(900)) / 10.0f;
		std::vector<float> now;
		es_round_rect(place, radius, &now, [](void* out, float x, float y)
		    { static_cast<std::vector<float>*>(out)->insert(static_cast<std::vector<float>*>(out)->end(), { x, y }); });
		std::vector<float> old;
		for (auto& vertex : OldGeometry::createRoundRect(place[0], place[1], place[2], place[3], radius))
			old.insert(old.end(), { vertex.pos.x(), vertex.pos.y() });
		check(old == now, "round rectangle " + std::to_string(old.size()) + " " + std::to_string(now.size()));
	}
}   // namespace

int main()
{
	for (int i = 0; i < 30000; ++i)
	{
		transforms();
		screens();
		roundRects();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
