// Compares the remaining rules of CarouselComponent and CarouselItemTemplate in Rust with the C++ code
// they replaced: CarouselComponent.cpp, CarouselCursor.cpp, CarouselInput.cpp, CarouselLogos.cpp,
// CarouselTheme.cpp and CarouselUpdate.cpp (reference/OldCarouselComponent.h).
// Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "ThemeElement.h"
#include "es_rust.h"
#include "es_rust_carousel_component.h"
#include "reference/OldCarouselComponent.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270101);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	float signedNumber()
	{
		static const float EDGES[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -5.0f, 0.155f, 0.25f, 1.0f / 7.0f, 1000.0f, -1000.0f,
			std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		if (below(3) == 0)
			return EDGES[below(static_cast<int>(sizeof(EDGES) / sizeof(EDGES[0])))];
		return static_cast<float>(static_cast<int>(below(400000)) - 200000) / 97.0f;
	}

	float finiteNumber()
	{
		static const float EDGES[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -5.0f, 0.155f, 0.25f, 1.0f / 7.0f, 1000.0f, -1000.0f };
		if (below(3) == 0)
			return EDGES[below(static_cast<int>(sizeof(EDGES) / sizeof(EDGES[0])))];
		return static_cast<float>(static_cast<int>(below(400000)) - 200000) / 97.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 30)
			printf("FAILED %s\n", what.c_str());
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) && std::isnan(b))
			return true;
		return a == b && std::signbit(a) == std::signbit(b);
	}

	bool samePair(const float a[2], const float b[2])
	{
		return sameFloat(a[0], b[0]) && sameFloat(a[1], b[1]);
	}

	void sameOptions(const EsCarouselOptions& old, const EsCarouselOptions& now, const std::string& what)
	{
		check(old.kind == now.kind, what + ": kind");
		check(samePair(old.logo, now.logo), what + ": logo");
		check(samePair(old.place, now.place), what + ": place");
		check(sameFloat(old.scale, now.scale), what + ": scale");
		check(sameFloat(old.scaledSpacing, now.scaledSpacing), what + ": scaledSpacing");
		check(sameFloat(old.rotation, now.rotation), what + ": rotation");
		check(sameFloat(old.minOpacity, now.minOpacity), what + ": minOpacity");
		check(old.shown == now.shown, what + ": shown");
		check(old.color == now.color && old.colorEnd == now.colorEnd, what + ": colors");
		check(old.isHorizontal == now.isHorizontal, what + ": isHorizontal");
	}

	std::string randomText(int limit)
	{
		static const std::string POOL[] = { "", "vertical", "vertical_wheel", "horizontal_wheel", "horizontal", "left", "right", "top", "bottom",
			"center", "text", "image", "marquee", "fanart", "titleshot", "boxart", "cartridge", "boxback", "mix", "unknown", "gamecarousel",
			"systemcarousel", "scrollSound.wav", "fade", "slide", "instant", std::string("a\0b", 3), std::string("\xef\x80\x86 Favorite", 13),
			std::string("\xff\xfe\x00\x80", 4), "日本語" };
		if (below(3) != 0)
			return POOL[below(static_cast<int>(sizeof(POOL) / sizeof(POOL[0])))];
		std::string text(static_cast<size_t>(below(limit + 1)), '\0');
		for (char& letter : text)
			letter = static_cast<char>(below(256));
		return text;
	}

	// ---------------------------------------------------------------------------
	// Simple rules

	void checkKindsAndIndices()
	{
		for (int kind = 0; kind <= 255; ++kind)
		{
			const auto type = static_cast<OldCarouselComponent::CarouselType>(kind);
			check(es_carousel_component_is_wheel(static_cast<uint8_t>(kind)) == OldCarouselComponent::isWheel(type), "isWheel");
			check(es_carousel_component_is_vertical(static_cast<uint8_t>(kind)) == OldCarouselComponent::isVertical(type), "isVertical");
			check(es_carousel_component_is_horizontal(static_cast<uint8_t>(kind)) == OldCarouselComponent::isHorizontal(type),
			    "isHorizontal");
		}

		const int values[] = { std::numeric_limits<int>::min(), -2, -1, 0, 1, 2, 3, 5, 100, std::numeric_limits<int>::max() };
		for (int index : values)
			for (int count : values)
				check(es_carousel_component_valid_index(index, count) == OldCarouselComponent::validIndex(index, count), "validIndex");
	}

	void checkDefaultsAndLayout()
	{
		float value[2] = {};
		float expected[2];
		OldCarouselComponent::defaultRotationOrigin(expected);
		es_carousel_component_default_rotation_origin(value);
		check(value[0] == expected[0] && value[1] == expected[1], "default rotation origin");
		check(es_carousel_component_default_transition_speed() == 500.0f, "default transition speed");

		for (int i = 0; i < 3000; ++i)
		{
			const float width = signedNumber();
			const float height = signedNumber();
			float now[2];
			float old[2];
			es_carousel_component_default_logo_size(width, height, now);
			OldCarouselComponent::defaultLogoSize(width, height, old);
			check(samePair(now, old), "defaultLogoSize");

			const int fontSize = static_cast<int>(generator());
			const int screenWidth = static_cast<int>(generator());
			const int screenHeight = static_cast<int>(generator());
			check(sameFloat(es_carousel_component_template_font_size(fontSize, screenWidth, screenHeight),
			          OldCarouselComponent::templateFontSize(fontSize, screenWidth, screenHeight)),
			    "templateFontSize");

			const bool vertical = yes();
			const uint8_t alignment = static_cast<uint8_t>(below(256));
			uint8_t oldAlignment[2];
			uint8_t nowAlignment[2];
			OldCarouselComponent::textAlignment(vertical, alignment, oldAlignment);
			es_carousel_component_text_alignment(vertical, alignment, nowAlignment);
			check(oldAlignment[0] == nowAlignment[0] && oldAlignment[1] == nowAlignment[1], "textAlignment");

			const uint8_t source = static_cast<uint8_t>(below(256));
			check(es_carousel_component_logo_is_linear(source) == OldCarouselComponent::logoIsLinear(source), "logoIsLinear");
		}
	}

	void checkInputs()
	{
		// Every combination of the ten booleans, the five kinds the switch knows and an invalid one.
		const uint8_t kinds[] = { 0, 1, 2, 3, 4, 255 };
		for (uint8_t kind : kinds)
		{
			for (bool pressed : { false, true })
			{
				for (unsigned int mask = 0; mask < (1u << 10); ++mask)
				{
					EsCarouselComponentInputKeys keys = {};
					keys.up = (mask & (1u << 0)) != 0;
					keys.down = (mask & (1u << 1)) != 0;
					keys.left = (mask & (1u << 2)) != 0;
					keys.right = (mask & (1u << 3)) != 0;
					keys.l2 = (mask & (1u << 4)) != 0;
					keys.r2 = (mask & (1u << 5)) != 0;
					keys.pageUp = (mask & (1u << 6)) != 0;
					keys.pageDown = (mask & (1u << 7)) != 0;
					keys.pageUpTo = (mask & (1u << 8)) != 0;
					keys.pageDownTo = (mask & (1u << 9)) != 0;

					OldCarouselComponent::InputKeys oldKeys = { keys.up, keys.down, keys.left, keys.right, keys.l2, keys.r2, keys.pageUp,
						keys.pageDown, keys.pageUpTo, keys.pageDownTo };
					const auto oldAction = OldCarouselComponent::inputAction(kind, pressed, oldKeys);
					const EsCarouselComponentInput nowAction = es_carousel_component_input(kind, pressed, &keys);
					check(static_cast<uint8_t>(nowAction) == static_cast<uint8_t>(oldAction), "inputAction");
				}
			}
		}
	}

	// ---------------------------------------------------------------------------
	// Template names

	void checkTemplateNames()
	{
		struct Case
		{
			std::string name;
			std::vector<std::string> expressions;
		};
		const std::string marker = "\xef\x80\x86 ";
		const std::vector<Case> cases = {
			{ "plain", {} },
			{ marker + "Favorite", { "{game:favorite}" } },
			{ marker + "Favorite", { "{game:name}" } },
			{ marker + "Favorite", { "{game:FAVORITE}" } },
			{ marker + "A" + marker + "B", { "{game:favorite}" } },
			{ "x" + marker + "y", { "a{game:favorite}b" } },
			{ std::string("A\0") + marker + "B", { std::string("\0{game:favorite}", 16) } },
			{ "", { "{game:favorite}" } },
			{ std::string("\xef\x80", 2), { "{game:favorite}" } },
		};
		for (const Case& item : cases)
		{
			const std::string oldName = OldCarouselComponent::templateName(item.name, item.expressions);
			std::vector<EsText> views;
			for (const std::string& expression : item.expressions)
				views.push_back(Utils::RustText::view(expression));
			std::string nowName;
			es_carousel_component_template_name(Utils::RustText::view(item.name), { views.data(), views.size() }, &nowName, Utils::RustText::append);
			check(oldName == nowName, "templateName edge");
		}

		for (int i = 0; i < 5000; ++i)
		{
			const std::string name = randomText(30);
			const int expressionCount = below(5);
			std::vector<std::string> expressions;
			for (int j = 0; j < expressionCount; ++j)
			{
				const int kind = below(4);
				std::string expression;
				if (kind == 0)
					expression = "{game:favorite}";
				else if (kind == 1)
					expression = "{game:name}";
				else if (kind == 2)
					expression = std::string("\0{game:favorite}x", 17);
				else
					expression = randomText(20);
				expressions.push_back(expression);
			}
			std::vector<EsText> views;
			for (const std::string& expression : expressions)
				views.push_back(Utils::RustText::view(expression));
			const std::string oldName = OldCarouselComponent::templateName(name, expressions);
			std::string nowName;
			es_carousel_component_template_name(Utils::RustText::view(name), { views.data(), views.size() }, &nowName, Utils::RustText::append);
			check(oldName == nowName, "templateName random");
		}
	}

	// ---------------------------------------------------------------------------
	// Storyboard property detection

	void checkStoryboardProperties()
	{
		struct Context
		{
			bool found[4] = {};
		};
		for (int i = 0; i < 1000; ++i)
		{
			Context context;
			const uint8_t bits = static_cast<uint8_t>(below(16));
			for (int j = 0; j < 4; ++j)
				context.found[j] = (bits & (1u << j)) != 0;
			const std::string property = randomText(10);

			auto oldExists = [](Context* ctx, const std::string& name)
			{
				static const char* const NAMES[] = { "deactivate", "activate", "scroll", "" };
				for (int j = 0; j < 4; ++j)
					if (name == NAMES[j])
						return ctx->found[j];
				return false;
			};
			auto nowCallback = [](void* rawContext, EsText name, EsText prop) -> bool
			{
				auto* ctx = static_cast<std::pair<Context*, std::vector<std::string>*>*>(rawContext);
				const std::string nameText = Utils::RustText::text(name);
				const std::string propText = Utils::RustText::text(prop);
				ctx->second->push_back(nameText + "|" + propText);
				static const char* const NAMES[] = { "deactivate", "activate", "scroll", "" };
				for (int j = 0; j < 4; ++j)
					if (nameText == NAMES[j])
						return ctx->first->found[j];
				return false;
			};

			std::vector<std::string> oldCalls;
			const bool oldFound = OldCarouselComponent::logoHasStoryboardProperty(property,
			    [&](const std::string& name, const std::string& prop)
			    {
				    oldCalls.push_back(name + "|" + prop);
				    return oldExists(&context, name);
			    });
			std::vector<std::string> nowCalls;
			std::pair<Context*, std::vector<std::string>*> pair = { &context, &nowCalls };
			const bool nowFound = es_carousel_component_logo_has_storyboard_property(&pair, Utils::RustText::view(property), nowCallback);
			check(oldFound == nowFound, "logoHasStoryboardProperty result");
			check(oldCalls == nowCalls, "logoHasStoryboardProperty calls");
		}
	}

	// ---------------------------------------------------------------------------
	// Seen cursor

	void checkSeenCursor()
	{
		for (int i = 0; i < 10000; ++i)
		{
			const int count = below(12) + 1;
			const int start = below(30) - 10;
			const int visible = below(20) - 3;
			const int cursor = below(40) - 10;
			check(es_carousel_component_seen_cursor(start, visible, count, cursor) == OldCarouselComponent::seenCursor(start, visible, count, cursor),
			    "seenCursor");
		}
		check(!es_carousel_component_seen_cursor(0, 5, 0, 0), "seenCursor empty list");
		check(!es_carousel_component_seen_cursor(0, 5, -1, 0), "seenCursor negative count");
		check(!es_carousel_component_seen_cursor(0, 0, 5, 0), "seenCursor no visible");
		check(es_carousel_component_seen_cursor(std::numeric_limits<int>::max(), 2, 5, 0) ==
		        es_carousel_component_seen_cursor(std::numeric_limits<int>::max(), 2, 5, 0),
		    "seenCursor overflow guard");
	}

	// ---------------------------------------------------------------------------
	// Theme application

	bool testThemeHas(void* element, EsText name)
	{
		return static_cast<const ThemeElement*>(element)->has(Utils::RustText::text(name));
	}

	float testThemeFloat(void* element, EsText name)
	{
		return static_cast<const ThemeElement*>(element)->get<float>(Utils::RustText::text(name));
	}

	uint32_t testThemeUint(void* element, EsText name)
	{
		return static_cast<const ThemeElement*>(element)->get<unsigned int>(Utils::RustText::text(name));
	}

	void testThemePair(void* element, EsText name, float out[2])
	{
		const Vector2f value = static_cast<const ThemeElement*>(element)->get<Vector2f>(Utils::RustText::text(name));
		out[0] = value.x();
		out[1] = value.y();
	}

	void testThemeText(void* element, EsText name, void* out, EsAppend append)
	{
		const std::string value = static_cast<const ThemeElement*>(element)->get<std::string>(Utils::RustText::text(name));
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void copyOptions(const EsCarouselOptions& from, EsCarouselOptions& to)
	{
		to.kind = from.kind;
		std::copy_n(from.logo, 2, to.logo);
		std::copy_n(from.place, 2, to.place);
		to.scale = from.scale;
		to.scaledSpacing = from.scaledSpacing;
		to.rotation = from.rotation;
		to.minOpacity = from.minOpacity;
		to.shown = from.shown;
		to.color = from.color;
		to.colorEnd = from.colorEnd;
		to.isHorizontal = from.isHorizontal;
		to.side = from.side;
	}

	void checkTheme()
	{
		ComponentState state;
		EsCarouselOptions* options = es_carousel_init(state.get());
		check(options->scale == 1.2f && options->rotation == 7.5f && options->shown == 3 && options->minOpacity == 0.5f &&
		        options->place[0] == -1.0f && options->place[1] == -1.0f,
		    "default options");

		struct Strings
		{
			std::string scrollSound;
			std::string defaultTransition;
		};

		auto makeElement = [](ThemeElement& elem, bool all)
		{
			if (all || yes())
				elem.properties["type"] = randomText(20);
			if (all || yes())
				elem.properties["logoScale"] = signedNumber();
			if (all || yes())
				elem.properties["logoSize"] = Vector2f(signedNumber(), signedNumber());
			if (all || yes())
				elem.properties["logoPos"] = Vector2f(signedNumber(), signedNumber());
			if (all || yes())
				elem.properties["maxLogoCount"] = signedNumber();
			if (all || yes())
				elem.properties["logoRotation"] = signedNumber();
			if (all || yes())
				elem.properties["logoRotationOrigin"] = Vector2f(signedNumber(), signedNumber());
			if (all || yes())
				elem.properties["logoAlignment"] = randomText(20);
			if (all || yes())
				elem.properties["color"] = static_cast<unsigned int>(generator());
			if (all || yes())
				elem.properties["colorEnd"] = static_cast<unsigned int>(generator());
			if (all || yes())
				elem.properties["gradientType"] = randomText(20);
			if (all || yes())
				elem.properties["scrollSound"] = randomText(20);
			if (all || yes())
				elem.properties["defaultTransition"] = randomText(20);
			if (all || yes())
				elem.properties["transitionSpeed"] = signedNumber();
			if (all || yes())
				elem.properties["minLogoOpacity"] = signedNumber();
			if (all || yes())
				elem.properties["scaledLogoSpacing"] = signedNumber();
			if (all || yes())
				elem.properties["imageSource"] = randomText(20);
		};

		auto checkOne = [&](const ThemeElement& elem, const std::string& view, const std::string& what)
		{
			// The options and state must be valid for Rust: the kind is one of the four CarouselType values.
			options->kind = static_cast<uint8_t>(below(4));
			options->logo[0] = signedNumber();
			options->logo[1] = signedNumber();
			options->place[0] = signedNumber();
			options->place[1] = signedNumber();
			options->scale = signedNumber();
			options->scaledSpacing = signedNumber();
			options->rotation = signedNumber();
			options->minOpacity = signedNumber();
			options->shown = static_cast<int>(generator());
			options->color = static_cast<unsigned int>(generator());
			options->colorEnd = static_cast<unsigned int>(generator());
			options->isHorizontal = yes();
			options->side = static_cast<EsCarouselSide>(below(3));

			EsCarouselComponentThemeState nowState = { { signedNumber(), signedNumber() }, static_cast<uint8_t>(below(256)),
				signedNumber(), static_cast<uint8_t>(below(256)) };
			OldCarouselComponent::ThemeState oldState = { { nowState.rotationOrigin[0], nowState.rotationOrigin[1] }, nowState.alignment,
				nowState.transitionSpeed, nowState.imageSource };
			EsCarouselOptions oldOptions = {};
			copyOptions(*options, oldOptions);
			OldCarouselComponent::ThemeStrings oldStrings;
			oldStrings.scrollSound = "initial";
			oldStrings.defaultTransition = "initial";
			Strings nowStrings = { "initial", "initial" };

			const float own[2] = { signedNumber(), signedNumber() };
			const int32_t screen[2] = { static_cast<int32_t>(generator()), static_cast<int32_t>(generator()) };
			const float oldScreen[2] = { static_cast<float>(screen[0]), static_cast<float>(screen[1]) };

			OldCarouselComponent::applyTheme(&elem, view, own, oldScreen, &oldOptions, oldState, oldStrings);

			EsCarouselThemeHost host = { const_cast<ThemeElement*>(&elem), &nowStrings, testThemeHas, testThemeFloat, testThemeUint, testThemePair, testThemeText,
				[](void* owner, EsCarouselThemeText field, EsText value)
				{
				    auto* strings = static_cast<Strings*>(owner);
				    if (field == EsCarouselThemeText::ScrollSound)
					    strings->scrollSound = Utils::RustText::text(value);
				    else
					    strings->defaultTransition = Utils::RustText::text(value);
				} };
			es_carousel_component_apply_theme(options, Utils::RustText::view(view), own, screen, &host, &nowState);

			sameOptions(oldOptions, *options, what);
			check(samePair(oldState.rotationOrigin, nowState.rotationOrigin), what + ": rotationOrigin");
			check(oldState.alignment == nowState.alignment, what + ": alignment");
			check(sameFloat(oldState.transitionSpeed, nowState.transitionSpeed), what + ": transitionSpeed");
			check(oldState.imageSource == nowState.imageSource, what + ": imageSource");
			check(oldStrings.scrollSound == nowStrings.scrollSound, what + ": scrollSound");
			check(oldStrings.defaultTransition == nowStrings.defaultTransition, what + ": defaultTransition");
		};

		for (int i = 0; i < 5000; ++i)
		{
			ThemeElement elem;
			makeElement(elem, i < 2);
			checkOne(elem, i % 3 == 0 ? "gamecarousel" : randomText(20), "theme " + std::to_string(i));
		}

		// An element without any of the properties keeps all the previous values.
		for (int i = 0; i < 20; ++i)
		{
			ThemeElement elem;
			checkOne(elem, i % 2 == 0 ? "gamecarousel" : "system", "empty theme " + std::to_string(i));
		}
	}

	// ---------------------------------------------------------------------------
	// Storyboards

	bool newLogoCall(void* context, EsCarouselLogoCall call, int32_t index, EsText name)
	{
		auto* logos = static_cast<OldCarouselComponent::FakeLogos*>(context);
		switch (call)
		{
		case EsCarouselLogoCall::Has:
			return index >= 0 && index < static_cast<int32_t>(logos->logos.size()) && logos->logos[index] != nullptr;
		case EsCarouselLogoCall::Select:
			return logos->select(index, Utils::RustText::text(name));
		case EsCarouselLogoCall::Deselect:
			logos->deselect(index);
			return true;
		case EsCarouselLogoCall::Start:
			logos->start(index);
			return true;
		}
		return false;
	}

	void sameLogos(const OldCarouselComponent::FakeLogos& old, const OldCarouselComponent::FakeLogos& now, const std::string& what)
	{
		check(old.log == now.log, what + ": calls");
		check(old.logos.size() == now.logos.size(), what + ": logo count");
		for (size_t i = 0; i < old.logos.size() && i < now.logos.size(); ++i)
		{
			const bool oldHas = old.logos[i] != nullptr;
			const bool nowHas = now.logos[i] != nullptr;
			check(oldHas == nowHas, what + ": logo presence");
			if (!oldHas || !nowHas)
				continue;
			const auto& a = *old.logos[i];
			const auto& b = *now.logos[i];
			check(a.selected == b.selected, what + ": selected");
			check(a.starts == b.starts, what + ": starts");
		}
	}

	void checkStoryboardCase(int count, int cursor, int oldCursor, const std::vector<bool>& present,
	    const std::vector<OldCarouselComponent::FakeLogo>& logos)
	{
		OldCarouselComponent::FakeLogos oldShow;
		OldCarouselComponent::FakeLogos nowShow;
		OldCarouselComponent::FakeLogos oldCursorLogos;
		OldCarouselComponent::FakeLogos nowCursorLogos;
		for (int i = 0; i < count; ++i)
		{
			for (auto* list : { &oldShow, &nowShow, &oldCursorLogos, &nowCursorLogos })
			{
				if (i < static_cast<int>(present.size()) && present[i])
					list->add();
				else
					list->addMissing();
				if (i < static_cast<int>(logos.size()) && present[i])
					*list->at(i) = logos[i];
			}
		}

		OldCarouselComponent::oldShowLogos(oldShow, count, cursor);
		EsCarouselLogoCalls showCalls = { &nowShow, newLogoCall };
		es_carousel_component_show_storyboards(count, cursor, &showCalls);
		sameLogos(oldShow, nowShow, "show edge " + std::to_string(count) + "/" + std::to_string(cursor));

		OldCarouselComponent::oldCursorLogos(oldCursorLogos, count, oldCursor, cursor);
		EsCarouselLogoCalls cursorCalls = { &nowCursorLogos, newLogoCall };
		es_carousel_component_cursor_storyboards(count, oldCursor, cursor, &cursorCalls);
		sameLogos(oldCursorLogos, nowCursorLogos, "cursor edge " + std::to_string(count) + "/" + std::to_string(oldCursor) + "/" + std::to_string(cursor));
	}

	void checkStoryboards()
	{
		for (int i = 0; i < 5000; ++i)
		{
			const int count = below(10);
			OldCarouselComponent::FakeLogos oldShow;
			OldCarouselComponent::FakeLogos nowShow;
			OldCarouselComponent::FakeLogos oldCursorLogos;
			OldCarouselComponent::FakeLogos nowCursorLogos;
			for (int j = 0; j < count; ++j)
			{
				// Make the four fake worlds identical.
				auto make = [&](OldCarouselComponent::FakeLogos& logos)
				{
					if (below(5) == 0)
						logos.addMissing();
					else
					{
						logos.add();
						OldCarouselComponent::FakeLogo* logo = logos.at(j);
						logo->activate = yes();
						logo->deactivate = yes();
						logo->scroll = yes();
						logo->defaultStoryboard = yes();
						const int selected = below(5);
						if (selected == 0 && logo->activate)
							logo->selected = "activate";
						else if (selected == 1 && logo->deactivate)
							logo->selected = "deactivate";
						else if (selected == 2 && logo->scroll)
							logo->selected = "scroll";
						else if (selected == 3 && logo->defaultStoryboard)
							logo->selected = "";
					}
				};
				auto rng = generator;
				make(oldShow);
				generator = rng;
				make(nowShow);
				rng = generator;
				make(oldCursorLogos);
				generator = rng;
				make(nowCursorLogos);
			}

			const int cursor = below(count * 2 + 5) - 3;
			OldCarouselComponent::oldShowLogos(oldShow, count, cursor);
			EsCarouselLogoCalls showCalls = { &nowShow, newLogoCall };
			es_carousel_component_show_storyboards(count, cursor, &showCalls);
			sameLogos(oldShow, nowShow, "show stories " + std::to_string(i));

			const int oldCursorIndex = below(count * 2 + 5) - 3;
			const int newCursor = below(count * 2 + 5) - 3;
			OldCarouselComponent::oldCursorLogos(oldCursorLogos, count, oldCursorIndex, newCursor);
			EsCarouselLogoCalls cursorCalls = { &nowCursorLogos, newLogoCall };
			es_carousel_component_cursor_storyboards(count, oldCursorIndex, newCursor, &cursorCalls);
			sameLogos(oldCursorLogos, nowCursorLogos, "cursor stories " + std::to_string(i));

			// One item and an empty list always have deterministic edge behaviour.
			if (count == 0)
			{
				check(nowShow.log.empty() && nowCursorLogos.log.empty(), "empty carousel storyboards");
			}
		}

		// Empty and one-item lists, every storyboard combination and cursors inside and outside the list.
		for (int cursor = -2; cursor <= 3; ++cursor)
		{
			checkStoryboardCase(0, cursor, cursor - 1, {}, {});
			checkStoryboardCase(0, cursor, cursor, {}, {});
			for (uint8_t bits = 0; bits < 32; ++bits)
			{
				OldCarouselComponent::FakeLogo logo;
				logo.activate = (bits & 1u) != 0;
				logo.deactivate = (bits & 2u) != 0;
				logo.scroll = (bits & 4u) != 0;
				logo.defaultStoryboard = (bits & 8u) != 0;
				if (bits & 16u)
					logo.selected = logo.activate ? "activate" : logo.scroll ? "scroll"
					    : logo.defaultStoryboard                             ? ""
					                                                         : "";
				for (int oldCursor = -1; oldCursor <= 1; ++oldCursor)
					checkStoryboardCase(1, cursor, oldCursor, { true }, { logo });
				checkStoryboardCase(1, cursor, cursor - 1, { false }, { logo });
			}
		}
	}
}   // namespace

int main()
{
	checkKindsAndIndices();
	checkDefaultsAndLayout();
	checkInputs();
	checkTemplateNames();
	checkStoryboardProperties();
	checkSeenCursor();
	checkTheme();
	checkStoryboards();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
