// Compares the sliders, the switches and the stacks of components of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldControls.h"

#include "utils/RustText.h"
#include "es_rust.h"

#include <cmath>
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

	void sliders()
	{
		static const float STEPS[] = { 1.0f, 2.0f, 10.0f, 0.1f, 0.5f, 0.25f, 0.01f, 1.5f, 0.0001f };
		static const float STARTS[] = { 0.0f, 0.0f, 1.0f, 10.0f, 40.0f, -20.0f, -1.5f };
		const float min = STARTS[below(7)];
		OldControls::Slider old = { min, min + 1.0f + static_cast<float>(below(1000)), STEPS[below(9)], 0.0f, below(2) == 0 };
		old.mValue = (old.mMax + old.mMin) / 2;
		EsSlider now = { old.mMin, old.mMax, old.mSingleIncrement, old.mValue, old.mIsAutoMode };

		for (int i = 0; i < 12; ++i)
		{
			const int action = below(6);
			const std::string what = "slider, action " + std::to_string(action);
			const bool isRight = below(2) == 0;
			if (action == 0)
			{
				const float value = below(4) == 0 ? min : min + number(1500) - 200.0f;
				old.setValue(value);
				es_slider_set(&now, value);
			}
			else if (action <= 2)
			{
				isRight ? old.right() : old.left();
				es_slider_set(&now, es_slider_moved(&now, isRight, false));
			}
			else if (action <= 4)
			{
				// C++ left the automatic value when the button was kept
				if (!(old.mIsAutoMode && old.getAuto() && !isRight))
					old.repeat(isRight ? old.mSingleIncrement : -old.mSingleIncrement);
				es_slider_set(&now, es_slider_moved(&now, isRight, true));
			}
			else
			{
				const float length = 1.0f + number(500);
				const int place = below(600) - 50;
				// C++ went from min to min + max: the same only when min is 0
				if (min == 0.0f)
				{
					old.drag(place, length);
					es_slider_set(&now, es_slider_at(&now, place, length));
				}
				else
				{
					const float value = es_slider_at(&now, place, length);
					const float part = static_cast<float>(place < 0 ? 0 : (static_cast<float>(place) >= length ? static_cast<int>(length) : place)) / length;
					const bool isAuto = part == 0.0f && old.mIsAutoMode;
					check(isAuto ? value == min - old.mSingleIncrement : std::abs(value - (min + part * (old.mMax - min))) <= 1e-4f * (std::abs(min) + old.mMax), "slider with the mouse");
				}
			}
			check(old.mValue == now.value && (old.mIsAutoMode && old.getAuto()) == es_slider_is_auto(&now), what + ": " + std::to_string(old.mValue) + " " + std::to_string(now.value));

			const float length = number(500);
			check(old.place(length) == es_slider_place(&now, length), "place of a slider");
			std::string text;
			es_slider_text(&now, now.value, Utils::RustText::view("%"), &text, Utils::RustText::append);
			check(old.text(old.mValue, "%") == text, "text of a slider: " + old.text(old.mValue, "%") + " " + text);
		}
	}

	void switches()
	{
		OldControls::Switch old = { below(2) == 0, below(2) == 0, below(2) == 0 };
		EsSwitch now = { old.mState, old.mHasAuto, old.mAutoState };
		for (int i = 0; i < 6; ++i)
		{
			const int press = below(3);
			const bool isDone = old.press(press);
			check(isDone == es_switch_press(&now, static_cast<EsPress>(press)), "switch");
			check(old.mState == now.isOn && (!old.mHasAuto || old.mAutoState == now.isAuto), "state of a switch");
		}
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
		sliders();
		switches();
		stacks();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
