// Compares the stars of the games, that are a component written in Rust, with the C++ class they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldRating.h"

#include "ComponentState.h"
#include "es_rust_widget.h"
#include "utils/RustText.h"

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

	Vector4f padding()
	{
		return below(3) == 0 ? Vector4f::Zero() : Vector4f(number(30), number(30), number(30), number(30));
	}

	void set(EsComponent* stars, const char* name, EsWidgetProperty value, bool isFromTheme)
	{
		const bool isKnown = es_widget_set_property(stars, Utils::RustText::view(name), &value, isFromTheme);
		check(isKnown == (isFromTheme || std::string(name) == "value"), std::string("set ") + name);
	}

	// What RatingComponent::applyTheme did with an element
	void dress(OldRating::Rating& old, EsComponent* stars)
	{
		const unsigned int color = generator();
		const unsigned int other = generator();
		const bool hasColor = below(3) != 0;
		const bool hasOther = below(2) == 0;
		if (hasColor)
			set(stars, "color", { ES_WIDGET_COLOR, false, color, {}, {} }, true);
		if (hasOther)
			set(stars, "unfilledColor", { ES_WIDGET_COLOR, false, other, {}, {} }, true);
		else
			es_rating_use_one_color(stars);
		if (hasColor)
			old.mColorShift = color;
		old.mUnfilledColor = hasOther ? other : old.mColorShift;

		static const char* const SIDES[] = { "left", "right", "center", "RIGHT" };
		const std::string side = SIDES[below(4)];
		set(stars, "horizontalAlignment", { ES_WIDGET_TEXT, false, 0, {}, Utils::RustText::view(side) }, true);
		old.isRight = side == "right";
	}

	void draw(const OldRating::Rating& old, EsComponent* stars)
	{
		WidgetRecorder recorder;
		recorder.isOnScreen = below(8) != 0;
		const Vector2f parent(number(200), number(200));
		recorder.render(stars, parent.x(), parent.y());
		check(old.render(parent, recorder.isOnScreen) == recorder.drawings, "drawing of the stars");
		check(recorder.textures == (recorder.drawings.empty() ? std::vector<int>() : std::vector<int>({ 1, 0 })), "their textures");
	}

	void stars()
	{
		OldRating::Rating old;
		ComponentState now;
		EsComponent* stars = now.get();
		es_rating_init(stars);
		stars->place.size[0] = old.mSize.x();
		stars->place.size[1] = old.mSize.y();
		draw(old, stars);

		for (int i = 0; i < 12; ++i)
		{
			const float value = below(3) == 0 ? static_cast<float>(below(8) - 1) / 5.0f : static_cast<float>(below(1200) - 100) / 1000.0f;
			switch (below(6))
			{
			case 0:
				old.mSize = Vector2f(below(3) == 0 ? 0.0f : number(600), below(3) == 0 ? 0.0f : number(200));
				old.mPadding = padding();
				for (int side = 0; side < 4; ++side)
					stars->place.padding[side] = old.mPadding[side];
				stars->place.size[0] = old.mSize.x();
				stars->place.size[1] = old.mSize.y();
				OldWidgets::sizeRating(old.mSize, old.mPadding);
				es_rating_fit(stars);
				break;
			case 1:
				old.mValue = Math::clamp(0.0f, 1.0f, value);
				es_rating_set_value(stars, value);
				break;
			case 2:
				old.mValue = Math::clamp(0.0f, 1.0f, value);
				set(stars, "value", { ES_WIDGET_NUMBER, false, 0, { value }, {} }, below(2) == 0);
				break;
			case 3:
				old.mValue = OldWidgets::nextRating(old.mValue);
				es_rating_press(stars);
				break;
			case 4:
				dress(old, stars);
				break;
			default:
				set(stars, "color", { ES_WIDGET_COLOR, false, 5, {}, {} }, false);   // an animation could not change it
				stars->place.opacity = static_cast<uint8_t>(below(256));
				stars->ambientOpacity = static_cast<uint8_t>(below(2) == 0 ? 255 : below(256));
				old.mOpacity = es_component_seen_opacity(stars);
			}
			check(old.mValue == es_rating_value(stars), "value of the stars");
			check(old.mSize == Vector2f(stars->place.size[0], stars->place.size[1]), "size of the stars");
			draw(old, stars);
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 40000; ++i)
	{
		stars();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
