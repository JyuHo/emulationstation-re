// Compares the rectangles of the themes, that are written in Rust, with the C++ class they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldRectangle.h"

#include "utils/RustText.h"
#include "ComponentState.h"
#include "TestTextures.h"

#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number()
	{
		static const float KNOWN[] = { 0.0f, 1.0f, 0.5f, 0.05f, 2.0f, 12.0f, -1.0f };
		return below(3) != 0 ? KNOWN[below(7)] : static_cast<float>(below(9000)) / 97.0f;
	}

	unsigned int color()
	{
		static const unsigned int KNOWN[] = { 0, 0xFF000000, 0xFFFFFFFF, 0x12345678 };
		return below(2) == 0 ? KNOWN[below(4)] : generator();
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	EsWidgetProperty get(const EsComponent* component, const std::string& name)
	{
		EsWidgetProperty result = {};
		es_widget_property(component, Utils::RustText::view(name), &result, [](void* out, const EsWidgetProperty* property)
		    { *static_cast<EsWidgetProperty*>(out) = *property; });
		return result;
	}

	// A property of any kind, as an animation or the theme gives it
	void set(OldRectangle::Rectangle& old, EsComponent* now, bool isFromTheme)
	{
		static const std::string COLORS[] = { "color", "colorEnd", "borderColor", "innerShadowColor", "outerShadowColor" };
		static const std::string NUMBERS[] = { "borderSize", "roundCorners", "innerShadowSize", "outerShadowSize" };
		unsigned int* const colors[] = { &old.mColor, &old.mColorEnd, &old.mBorderColor, &old.mInnerShadowColor, &old.mOuterShadowColor };
		float* const numbers[] = { &old.mBorderSize, &old.mRoundCorners, &old.mInnerShadowSize, &old.mOuterShadowSize };

		const int which = below(10);
		std::string name = which < 5 ? COLORS[which] : which < 9 ? NUMBERS[which - 5]
		                                                         : "gradientType";
		EsWidgetProperty value = {};
		std::string text = below(2) == 0 ? "horizontal" : "vertical";
		const bool isOther = !isFromTheme && below(6) == 0;   // a theme always has the right kind
		const int kind = isOther ? below(3) : which < 5 ? 0
		    : which < 9                                 ? 1
		                                                : 2;
		bool isKnown = true;
		if (kind == 0)
		{
			value.kind = ES_WIDGET_COLOR;
			value.color = color();
			isKnown = which < 5;
			if (isKnown)
				*colors[which] = value.color;
			if (which == 1 && isFromTheme)
				old.mGradient = true;
		}
		else if (kind == 1)
		{
			value.kind = ES_WIDGET_NUMBER;
			value.numbers[0] = number();
			isKnown = which >= 5 && which < 9;
			if (isKnown)
				*numbers[which - 5] = value.numbers[0];
		}
		else
		{
			value.kind = ES_WIDGET_TEXT;
			value.text = Utils::RustText::view(text);
			isKnown = which == 9;
			if (isKnown)
			{
				old.mGradient = true;
				old.mGradientHorizontal = text == "horizontal";
			}
		}

		const bool isSet = es_widget_set_property(now, Utils::RustText::view(name), &value, isFromTheme);
		check(isFromTheme || isSet == isKnown, "set " + name);
		if (which < 5)
			check(get(now, name).kind == ES_WIDGET_COLOR && get(now, name).color == *colors[which], "get " + name);
		else if (which < 9)
			check(get(now, name).kind == ES_WIDGET_NUMBER && get(now, name).numbers[0] == *numbers[which - 5], "get " + name);
		else
			check(get(now, name).kind == ES_WIDGET_NONE, "get " + name);
	}

	void move(OldRectangle::Rectangle& old, EsComponent* now)
	{
		old.mPosition = Vector2f(static_cast<float>(below(900)), static_cast<float>(below(900)));
		old.mSize = Vector2f(static_cast<float>(below(900)), static_cast<float>(below(900)));
		old.mRotation = below(4) == 0 ? 1.5f : 0.0f;
		old.mVisible = below(6) != 0;
		now->place.position[0] = old.mPosition.x();
		now->place.position[1] = old.mPosition.y();
		now->place.size[0] = old.mSize.x();
		now->place.size[1] = old.mSize.y();
		// Turned around its own corner, that does not move
		now->place.rotationOrigin[0] = now->place.rotationOrigin[1] = 0.0f;
		now->place.rotation = old.mRotation;
		now->place.isVisible = old.mVisible;
		now->isMoved = true;
	}

	void rectangles(const TestTextures& textures)
	{
		OldRectangle::Rectangle old;
		ComponentState now;
		es_rectangle_init(now.get(), textures.now);
		check(get(now.get(), "pos").kind == ES_WIDGET_NONE, "a property of all the components");

		for (int i = 0; i < 25; ++i)
		{
			if (below(4) == 0)
				move(old, now.get());
			else
				set(old, now.get(), i < 8);

			WidgetRecorder recorder;
			recorder.isOnScreen = below(8) != 0;
			recorder.hasTexture = below(8) != 0;
			const Vector2f parent(static_cast<float>(below(200)), static_cast<float>(below(200)));
			recorder.render(now.get(), parent.x(), parent.y());
			check(old.render(parent, old.mRotation == 0.0f, recorder) == recorder.drawings, "drawing of a rectangle");
			check(recorder.textures.empty() || (recorder.textures.size() == 1 && recorder.textures[0].width == 4), "its picture");

			std::map<std::string, std::string> parameters;
			es_widget_shader(now.get(), &parameters, [](void* out, EsText name, EsText value)
			    { (*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(name)] = Utils::RustText::text(value); });
			check(old.parameters() == parameters, "what the shader needs");
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 40000; ++i)
		rectangles(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
