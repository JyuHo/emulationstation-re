// Compares the switches, the sliders and the buttons of the menus, that are components written in Rust, with the C++
// classes they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldMenuControls.h"

#include "es_rust_controls.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261228);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	unsigned int color()
	{
		return static_cast<unsigned int>(generator());
	}

	bool yes()
	{
		return below(2) == 0;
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

	EsText view(const std::string& text)
	{
		return Utils::RustText::view(text);
	}

	std::string picture()
	{
		return below(12) == 0 ? "" : TestTextures::path(below(TestTextures::SIZES), yes());
	}

	std::string words()
	{
		static const char* const PARTS[] = { "OK", "CANCEL", "a", " ", "é", "日本", "SAVE THE CHANGES", "i" };
		std::string text;
		for (int count = below(4); count > 0; --count)
			text += PARTS[below(8)];
		return text;
	}

	// Rust does not take the corners of a frame away to add them again: the last digit is not always the same
	bool isNear(const Drawing& a, const Drawing& b)
	{
		const auto isSame = [](float one, float other)
		{ return std::abs(one - other) < 0.001f || one == other; };
		return a.kind == b.kind && a.colors == b.colors && std::equal(a.numbers.begin(), a.numbers.end(), b.numbers.begin(), b.numbers.end(), isSame);
	}

	// What is drawn on both sides, one after the other
	template<typename Old>
	void draw(Old& old, EsComponent* now, const std::string& what)
	{
		WidgetRecorder before;
		WidgetRecorder after;
		before.isOnScreen = after.isOnScreen = below(10) != 0;
		before.hasTexture = after.hasTexture = below(10) != 0;
		const Vector2f parent(number(300), number(300));
		TestFonts::recorder() = &before;
		old.draw(before, parent);
		TestFonts::recorder() = &after;
		after.render(now, parent.x(), parent.y());
		TestFonts::recorder() = nullptr;

		std::erase_if(after.drawings, [](const Drawing& drawing)
		    { return drawing.kind == 'c'; });
		check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "drawing of " + what);
		const auto isSame = [](const EsPixels& a, const EsPixels& b)
		{ return a.width == b.width && a.height == b.height; };
		check(std::equal(before.textures.begin(), before.textures.end(), after.textures.begin(), after.textures.end(), isSame), "the pictures of " + what);
	}

	void fade(OldMenuControls::Component& old, EsComponent* now)
	{
		const auto opacity = static_cast<unsigned char>(yes() ? 255 : below(256));
		now->ambientOpacity = old.mState->ambientOpacity = static_cast<unsigned char>(yes() ? 255 : below(256));
		now->place.opacity = opacity;
		old.setOpacity(opacity);
	}

	Vector2f resize(EsComponent* now)
	{
		const Vector2f size(number(400), number(90));
		now->place.size[0] = size.x();
		now->place.size[1] = size.y();
		return size;
	}

	void changeSwitch(OldMenuControls::Switch& old, EsComponent* now)
	{
		auto& state = old.mNow;
		switch (below(7))
		{
		case 0:
			state.mState = old.mInitialState = yes();
			es_switch_start(now, state.mState);
			break;
		case 1:
			state = { yes(), yes(), yes() };
			es_switch_set(now, { state.mState, state.mHasAuto, state.mAutoState });
			break;
		case 2:
			fade(old, now);
			return;
		case 3:
			old.mSize = resize(now);
			old.mImage.setSize(old.mSize);
			es_switch_fit(now);
			return;
		case 4:
		{
			const unsigned int shade = color();
			old.mImage.setColorShift(shade);
			es_switch_set_color(now, shade);
			return;
		}
		default:
		{
			const int press = below(3);
			check(state.press(press) == es_switch_press(now, static_cast<EsPress>(press)), "a button on a switch");
		}
		}
		old.show();
	}

	void switches(const TestTextures& textures)
	{
		const OldMenuControls::Switch::Look look = { picture(), picture(), picture(), color(), 1.0f + number(60), yes() };
		const OldControls::Switch start = { yes(), yes(), yes() };
		OldMenuControls::Switch old(textures.old, look, start);

		const ComponentState now;
		const EsSwitchLook given = { view(look.on), view(look.off), view(look.onoffauto), look.color, look.height, look.isRTL };
		es_switch_init(now.get(), textures.now, &given, { start.mState, start.mHasAuto, start.mAutoState });
		float size[2];
		es_switch_size(now.get(), size);
		std::copy_n(size, 2, now->place.size);

		for (int i = 0; i < 10; ++i)
		{
			const EsSwitch state = es_switch_get(now.get());
			check(old.mNow.mState == state.isOn && old.mNow.mHasAuto == state.hasAuto && old.mNow.mAutoState == state.isAuto, "state of a switch");
			check(old.changed() == es_switch_is_changed(now.get()), "whether a switch is changed");
			check(old.mSize == Vector2f(now->place.size[0], now->place.size[1]), "size of a switch");
			draw(old, now.get(), "a switch");
			changeSwitch(old, now.get());
		}
	}

	void setSize(OldMenuControls::Slider& old, EsComponent* now, const Vector2f& size)
	{
		old.setSize(size);
		now->place.size[0] = size.x();
		now->place.size[1] = size.y();
		EsFont* const font = TestFonts::open(static_cast<int>(size.y()));
		es_slider_fit(now, font);
		es_font_close(font);   // the slider keeps it
	}

	void elapse(OldMenuControls::Slider& old, EsComponent* now)
	{
		const int elapsed = below(3) == 0 ? below(900) : below(60);
		std::vector<float> before;
		std::vector<float> after;
		old.update(elapsed, before);
		for (int left = elapsed; es_slider_elapse(now, left); left = 0)
			after.push_back(es_slider_value(now));
		check(before == after, "the values while a button is kept");
	}

	void changeSlider(OldMenuControls::Slider& old, EsComponent* now)
	{
		switch (below(9))
		{
		case 0:
		{
			const float value = below(4) == 0 ? old.mNow.mMin : old.mNow.mMin + number(1500) - 200.0f;
			check(old.setValue(value) == es_slider_set(now, value), "a new value");
			break;
		}
		case 1:
		case 2:
		{
			const bool isRight = yes();
			const bool isDown = below(3) != 0;
			bool isDone = false;
			bool isChanged = false;
			const bool isCalled = old.press(isRight, isDown, isDone);
			es_slider_release(now);
			check(isDone == (isDown && es_slider_press(now, isRight, &isChanged)) && isCalled == isChanged, "a button on a slider");
			break;
		}
		case 3:
		{
			const int place = below(500) - 50;
			check(old.drag(place) == es_slider_drag(now, place), "the mouse on a slider");
			break;
		}
		case 4:
		{
			const bool isAuto = yes();
			old.setAuto(isAuto);
			es_slider_set_auto(now, isAuto);
			break;
		}
		case 5:
			setSize(old, now, Vector2f(number(400), 1.0f + number(60)));
			break;
		case 6:
			fade(old, now);
			break;
		case 7:
		{
			const unsigned int shade = color();
			old.setColor(shade);
			es_slider_set_color(now, shade);
			break;
		}
		default:
			elapse(old, now);
		}
	}

	void checkSlider(const OldMenuControls::Slider& old, EsComponent* now)
	{
		check(old.mNow.mValue == es_slider_value(now), "value of a slider: " + std::to_string(old.mNow.mValue) + " " + std::to_string(es_slider_value(now)));
		check(old.isAuto() == es_slider_is_auto(now), "automatic slider");
		std::string text;
		es_slider_text(now, &text, Utils::RustText::append);
		check(old.mNow.text(old.mNow.mValue, old.mSuffix) == text, "text of a slider");

		float knob[4];
		check(old.isAuto() != es_slider_knob(now, knob), "whether there is a knob");
		if (old.isAuto())
			return;
		const Vector2f size = old.mKnob.getSize();
		const float* const middle = old.mKnob.mState->place.position;
		check(knob[0] == middle[0] - size.x() / 2 && knob[1] == middle[1] - size.y() / 2 && knob[2] == size.x() && knob[3] == size.y(), "place of the knob");
	}

	void sliders(const TestTextures& textures)
	{
		static constexpr float STEPS[] = { 1.0f, 2.0f, 10.0f, 0.1f, 0.5f, 0.25f, 0.01f, 1.5f, 0.0001f };
		static constexpr float STARTS[] = { 0.0f, 0.0f, 1.0f, 10.0f, 40.0f, -20.0f, -1.5f };
		const float min = STARTS[below(7)];
		OldControls::Slider start = { min, min + 1.0f + static_cast<float>(below(1000)), STEPS[below(9)], 0.0f, yes() };
		start.mValue = (start.mMax + start.mMin) / 2;
		const std::string suffix = yes() ? "%" : "";
		const std::string knob = picture();
		const unsigned int shade = color();
		OldMenuControls::Slider old(textures.old, start, suffix, knob, shade);

		const ComponentState now;
		const EsSlider given = { start.mMin, start.mMax, start.mSingleIncrement, start.mValue, start.mIsAutoMode };
		es_slider_init(now.get(), textures.now, &given, view(suffix), view(knob), shade);
		setSize(old, now.get(), Vector2f(number(400), 1.0f + number(60)));

		for (int i = 0; i < 14; ++i)
		{
			checkSlider(old, now.get());
			draw(old, now.get(), "a slider");
			changeSlider(old, now.get());
		}
	}

	void setText(OldMenuControls::Button& old, EsComponent* now)
	{
		const std::string text = words();
		old.setText(text);
		float size[2];
		es_button_set_text(now, view(text), size);
		std::copy_n(size, 2, now->place.size);
		es_button_fit(now);
		check(old.mSize == Vector2f(now->place.size[0], now->place.size[1]), "size of a button");
	}

	void changeButton(OldMenuControls::Button& old, EsComponent* now)
	{
		switch (below(9))
		{
		case 0:
			setText(old, now);
			break;
		case 1:
			old.mFocused = yes();
			es_button_select(now, old.mFocused);
			break;
		case 2:
			old.mIsUsable = below(4) != 0;
			es_button_set_usable(now, old.mIsUsable);
			break;
		case 3:
			old.mNewColor = yes();
			old.mModdedColor = color();
			es_button_set_color(now, old.mNewColor ? &old.mModdedColor : nullptr);
			break;
		case 4:
			old.mRenderNonFocusedBackground = yes();
			es_button_set_frame(now, old.mRenderNonFocusedBackground);
			break;
		case 5:
			now->isUnderMouse = old.mState->isUnderMouse = yes();
			old.mMousePressed = yes();
			es_button_set_pressed(now, old.mMousePressed);
			break;
		case 6:
			for (int side = 0; side < 4; ++side)
				now->place.padding[side] = old.mState->place.padding[side] = yes() ? 0.0f : number(20);
			old.setSize(old.mSize);
			es_button_fit(now);
			break;
		case 7:
			old.setSize(resize(now));
			es_button_fit(now);
			break;
		default:
			fade(old, now);
		}
		old.updateImage();
	}

	void buttons(const TestTextures& textures, EsFont* font)
	{
		static const std::string DEFAULT = ":/frame.png";
		const float corner = yes() ? 16.0f : number(3);
		const OldMenuControls::Button::Look look = {
			below(6) == 0 ? DEFAULT : TestTextures::path(below(TestTextures::SIZES), false),
			TestTextures::path(below(TestTextures::SIZES), false),
			{ corner, yes() ? corner : number(30) },
			color(),
			color(),
			color(),
		};
		const bool isUsable = below(4) != 0;
		OldMenuControls::Button old(textures.old, look, font, isUsable);

		const ComponentState now;
		const EsButtonLook given = { view(look.path), view(look.filledPath), { look.corner[0], look.corner[1] }, { look.textColor, look.selectedColor }, { look.textColor, look.selectorColor } };
		es_button_init(now.get(), textures.now, &given, font, isUsable);
		setText(old, now.get());

		for (int i = 0; i < 12; ++i)
		{
			draw(old, now.get(), "a button");
			changeButton(old, now.get());
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	EsFont* const font = TestFonts::open(24);
	for (int i = 0; i < 4000; ++i)
	{
		switches(textures);
		sliders(textures);
		buttons(textures, font);
	}
	es_font_close(font);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
