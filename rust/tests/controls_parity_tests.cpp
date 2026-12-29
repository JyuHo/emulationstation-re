// Compares the stacks of components of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldControls.h"

#include "es_rust.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// As StackPanelComponent does it now
	void layout(std::vector<OldControls::Child>& children, const Vector2f& panel, float separator, bool isHorizontal, bool isReversed)
	{
		using OldControls::Child;
		EsStack stack = es_stack_start(&panel.x(), separator, isHorizontal, isReversed);
		for (auto& child : children)
		{
			const bool isPicture = child.kind == Child::PICTURE;
			const bool isText = isHorizontal && child.kind == Child::TEXT;
			const EsStackRoom room = isHorizontal ? es_stack_room(&stack, child.size.x()) : EsStackRoom{};
			const Vector2f size = isHorizontal ? Vector2f(room.width, panel.y()) : Vector2f(panel.x(), child.size.y());
			if (isPicture)
				child.setMaxSize(isHorizontal ? child.size.x() : size.x(), size.y());
			else if (isText)
			{
				child.setSize(Vector2f(0, size.y()));
				child.setSize(Vector2f(Math::min(size.x(), child.size.x()), size.y()));
			}
			else if (child.size != size)
				child.setSize(size);

			const EsStackItem item = { { child.size.x(), child.size.y() }, { child.origin.x(), child.origin.y() }, { child.position.x(), child.position.y() }, isPicture };
			float place[2];
			es_stack_add(&stack, &item, isHorizontal ? &room : nullptr, isText, place);
			child.position = Vector2f(place[0], place[1]);
		}
	}

	void stacks()
	{
		using OldControls::Child;
		std::vector<Child> old;
		for (int count = below(8); count > 0; --count)
		{
			const float width = below(8) == 0 ? 0.0f : 1.0f + number(150);
			Child child = { static_cast<Child::Kind>(below(3)), Vector2f(width, 1.0f + number(60)), Vector2f(static_cast<float>(below(3)) / 2.0f, static_cast<float>(below(3)) / 2.0f), Vector2f(number(100), number(100)), 1.0f + number(200) };
			if (child.kind == Child::PICTURE)
				child.size.x() = 1.0f + number(150);
			old.push_back(child);
		}
		auto now = old;
		const Vector2f panel(number(600), number(400));
		const float separator = below(2) == 0 ? 0.0f : number(20);
		const bool isHorizontal = below(3) != 0;
		const bool isReversed = below(2) == 0;
		OldControls::performLayout(old, panel, separator, isHorizontal, isReversed);
		layout(now, panel, separator, isHorizontal, isReversed);
		for (size_t i = 0; i < old.size(); ++i)
			check(old[i].size == now[i].size && old[i].position == now[i].position, "component " + std::to_string(i) + " of a stack");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		stacks();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
