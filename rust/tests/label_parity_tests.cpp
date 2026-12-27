// Compares the texts of the themes and the menus, that are written in Rust, with the C++ class they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldLabel.h"

#include "utils/RustText.h"
#include "ComponentState.h"
#include "es_rust_label.h"

#include <algorithm>
#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float length()
	{
		static const float KNOWN[] = { 0.0f, 100.0f, 33.0f, 640.0f };
		return below(3) == 0 ? KNOWN[below(4)] : static_cast<float>(below(80000)) / 97.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	EsWidgetProperty color(unsigned int value)
	{
		return { ES_WIDGET_COLOR, false, value, {}, {} };
	}

	EsWidgetProperty numbers(EsWidgetPropertyKind kind, float a, float b = 0.0f)
	{
		return { kind, false, 0, { a, b }, {} };
	}

	struct Pair
	{
		OldLabel::Label old;
		ComponentState now;
		EsTextOptions* options = es_label_init(now.get());

		void set(const std::string& name, const EsWidgetProperty& value, bool isFromTheme)
		{
			check(es_widget_set_property(now.get(), Utils::RustText::view(name), &value, isFromTheme), "set " + name);
		}

		void changeText()
		{
			old.mText = below(6) == 0 ? "" : "text";
			old.mWidth = length() * 2.0f;
			old.mHeight = length();
			old.mLineHeight = 10.0f + length() / 20.0f;
			old.mAlphabetWidth = 1.0f + length();
			old.mTextLength = -1;
			old.restart();
			es_label_forget_length(now.get());
			es_label_restart(now.get(), !old.mText.empty());
		}

		void changeScroll()
		{
			const int kind = below(3);
			old.mAutoScroll = static_cast<OldLabel::AutoScrollType>(kind);
			options->scroll = static_cast<EsTextScroll>(kind);
			old.mMultiline = static_cast<OldLabel::MultiLineType>(options->lines = static_cast<uint8_t>(below(3)));
			if (below(2) == 0)
			{
				old.mAutoScrollDelay = below(9000);
				old.mAutoScrollSpeed = 1 + below(300);
				set("autoScrollDelay", color(old.mAutoScrollDelay), false);
				set("autoScrollSpeed", color(old.mAutoScrollSpeed), false);
			}
			else
			{
				const float delay = length() * 2000.0f - 500.0f;
				const float speed = length() * 2000.0f - 500.0f;
				old.mAutoScrollDelay = (int)std::clamp(delay, 0.0f, 1000000.0f);
				old.mAutoScrollSpeed = (int)std::clamp(speed, 10.0f, 1000000.0f);
				setFromTheme("autoScrollDelay", numbers(ES_WIDGET_NUMBER, delay));
				setFromTheme("autoScrollSpeed", numbers(ES_WIDGET_NUMBER, speed));
			}
			old.mTextLength = -1;
			old.resetTime();
			es_label_forget_length(now.get());
			es_label_wait(now.get(), !old.mText.empty());
		}

		void setFromTheme(const std::string& name, const EsWidgetProperty& value)
		{
			es_widget_set_property(now.get(), Utils::RustText::view(name), &value, true);
		}

		void changePlace()
		{
			old.mSize = Vector2f(length(), length());
			old.mPadding = below(2) == 0 ? Vector4f::Zero() : Vector4f(length() / 20.0f, length() / 20.0f, length() / 20.0f, length() / 20.0f);
			old.mVisible = below(8) != 0;
			old.mShowing = below(6) != 0;
			old.mRotation = below(5) == 0 ? 1.5f : 0.0f;
			old.mTextLength = -1;
			es_label_forget_length(now.get());
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			std::copy_n(&old.mPadding.x(), 4, now->place.padding);
			now->place.position[0] = length();
			now->place.position[1] = length();
			now->place.rotation = old.mRotation;
			now->place.isVisible = old.mVisible;
			now->isShowing = old.mShowing;
			old.mHorizontal = options->horizontal = static_cast<int8_t>(below(3) - 1);
			old.mVertical = options->vertical = static_cast<int8_t>(below(3) - 1);
			old.mIsExtra = options->isExtra = below(2) == 0;
		}

		void changeLook()
		{
			old.mColor = options->color = below(8) == 0 ? 0xFFFFFF00 : generator();
			old.mOpacity = now->place.opacity = static_cast<unsigned char>(below(256));
			old.mBgColor = below(3) == 0 ? 0 : generator();
			const bool isFromTheme = below(2) == 0;
			old.mRenderBackground = isFromTheme || old.mBgColor != 0;
			set("backgroundColor", color(old.mBgColor), isFromTheme);
			check(options->hasBackground == old.mRenderBackground, "background");
			old.mReflection = Vector2f(static_cast<float>(below(5)) / 4.0f, static_cast<float>(below(5)) / 4.0f);
			set("reflexion", numbers(ES_WIDGET_PAIR, old.mReflection.x(), old.mReflection.y()), below(2) == 0);
			old.mReflectOnBorders = below(2) == 0;
			setFromTheme("reflexionOnFrame", { ES_WIDGET_BOOL, old.mReflectOnBorders, 0, {}, {} });
		}

		// Only kept for C++, that draws it
		void changeGlow()
		{
			const uint32_t glow = generator();
			const Vector2f offset(length(), length());
			const float size = static_cast<float>(below(80)) / 7.0f;
			set("glowColor", color(glow), below(2) == 0);
			set("glowSize", numbers(ES_WIDGET_NUMBER, size), below(2) == 0);
			set("glowOffset", numbers(ES_WIDGET_PAIR, offset.x(), offset.y()), below(2) == 0);
			check(options->glowColor == glow && options->glowSize == static_cast<uint32_t>(size) && options->glowOffset[0] == offset.x() && options->glowOffset[1] == offset.y(), "glow");
			check(get("glowColor").color == glow && get("glowSize").color == static_cast<uint32_t>(size) && get("glowOffset").numbers[1] == offset.y(), "get the glow");
		}

		EsWidgetProperty get(const std::string& name) const
		{
			EsWidgetProperty found = {};
			es_widget_property(now.get(), Utils::RustText::view(name), &found, [](void* out, const EsWidgetProperty* property)
			    { *static_cast<EsWidgetProperty*>(out) = *property; });
			return found;
		}

		void checkProperties()
		{
			check(get("color").color == old.mColor && get("backgroundColor").color == old.mBgColor, "get the colors");
			check(get("reflexion").numbers[0] == old.mReflection.x() && get("reflexion").numbers[1] == old.mReflection.y(), "get the reflection");
			check(get("lineSpacing").numbers[0] == 1.5f, "get the space between the lines");
			check(get("autoScrollDelay").color == static_cast<unsigned int>(old.mAutoScrollDelay) && get("autoScrollSpeed").color == static_cast<unsigned int>(old.mAutoScrollSpeed), "get the times");
			check(get("singleLineScroll").isTrue == (old.mAutoScroll == OldLabel::HORIZONTAL), "get singleLineScroll");
			static const std::string SCROLLS[] = { "", "horizontal", "vertical" };
			static const std::string LINES[] = { "", "true", "false" };
			check(Utils::RustText::text(get("autoScroll").text) == SCROLLS[old.mAutoScroll], "get autoScroll");
			check(Utils::RustText::text(get("multiLine").text) == LINES[old.mMultiline], "get multiLine");
		}

		void goOn()
		{
			const int elapsed = below(4) == 0 ? below(9000) : below(200);
			EsLabelFont font = {};
			font.context = &old;
			font.letters = [](void* context)
			{ return static_cast<OldLabel::Label*>(context)->mAlphabetWidth; };
			font.length = [](void* context, bool hasLines)
			{
				const auto* label = static_cast<OldLabel::Label*>(context);
				return hasLines ? label->mHeight : label->mWidth;
			};
			es_label_go_on(now.get(), elapsed, &font);
			old.update(elapsed);
		}

		void draw()
		{
			WidgetRecorder recorder;
			recorder.isOnScreen = below(8) != 0;
			recorder.hasText = !old.mText.empty();
			recorder.text[0] = old.mWidth;
			recorder.text[1] = old.mHeight;
			recorder.text[2] = old.mLineHeight;
			now->isMoved = true;
			es_component_update_transform(now.get(), now->place.size);
			Transform4x4f parent = Transform4x4f::Identity();
			parent.translate(static_cast<float>(below(200)), static_cast<float>(below(200)));
			Transform4x4f own;
			std::copy_n(now->transform, 16, &own.r0().x());
			recorder.render(now.get(), parent.r3().x(), parent.r3().y());
			check(old.render(parent * own, recorder) == recorder.drawings, "drawing of a text");
		}
	};

	void texts()
	{
		Pair pair;
		for (int i = 0; i < 60; ++i)
		{
			switch (i < 5 ? i : below(24))
			{
			case 0:
				pair.changeText();
				break;
			case 1:
				pair.changeScroll();
				break;
			case 2:
				pair.changePlace();
				break;
			case 3:
				pair.changeLook();
				break;
			case 4:
				pair.changeGlow();
				break;
			default:
				pair.goOn();
			}
			pair.checkProperties();
			pair.draw();
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 20000; ++i)
		texts();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
