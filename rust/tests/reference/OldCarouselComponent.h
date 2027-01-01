#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_CAROUSEL_COMPONENT_H
#define ES_RUST_TESTS_REFERENCE_OLD_CAROUSEL_COMPONENT_H

// The C++ rules of CarouselComponent.cpp, CarouselCursor.cpp, CarouselInput.cpp, CarouselLogos.cpp,
// CarouselTheme.cpp and CarouselUpdate.cpp before the Rust port, for carousel_component_parity_tests.cpp.

#include "ThemeElement.h"
#include "es_rust.h"
#include "es_rust_core_components_b.h"
#include "math/Vector2f.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace OldCarouselComponent
{
	enum class CarouselType : unsigned int
	{
		HORIZONTAL = 0,
		VERTICAL = 1,
		VERTICAL_WHEEL = 2,
		HORIZONTAL_WHEEL = 3
	};

	inline bool isWheel(CarouselType type)
	{
		return type == CarouselType::VERTICAL_WHEEL || type == CarouselType::HORIZONTAL_WHEEL;
	}

	inline bool isVertical(CarouselType type)
	{
		return type == CarouselType::VERTICAL || type == CarouselType::VERTICAL_WHEEL;
	}

	inline bool isHorizontal(CarouselType type)
	{
		return type == CarouselType::HORIZONTAL || type == CarouselType::HORIZONTAL_WHEEL;
	}

	inline bool validIndex(int index, int count)
	{
		return index >= 0 && index < count;
	}

	inline void defaultLogoSize(float width, float height, float out[2])
	{
		out[0] = 0.25f * width;
		out[1] = 0.155f * height;
	}

	inline void defaultRotationOrigin(float out[2])
	{
		out[0] = -5;
		out[1] = 0.5f;
	}

	inline float defaultTransitionSpeed()
	{
		return 500;
	}

	inline void textAlignment(bool vertical, uint8_t alignment, uint8_t out[2])
	{
		if (vertical)
		{
			out[0] = alignment;
			out[1] = 1;   // ALIGN_CENTER
		}
		else
		{
			out[0] = 1;   // ALIGN_CENTER
			out[1] = alignment;
		}
	}

	inline float templateFontSize(int fontSize, int screenWidth, int screenHeight)
	{
		return fontSize / ((float)std::min(screenHeight, screenWidth));
	}

	inline bool logoIsLinear(uint8_t source)
	{
		return source == 2;   // CarouselImageSource::IMAGE
	}

	template <typename Exists>
	inline bool logoHasStoryboardProperty(const std::string& property, Exists exists)
	{
		return exists("deactivate", property) || exists("activate", property) || exists("scroll", property) || exists("", property);
	}

	inline std::string templateName(const std::string& name, const std::vector<std::string>& expressions)
	{
		std::string result = name;
		if (Utils::String::containsIgnoreCase(result, "\xef\x80\x86 "))
		{
			bool hasFavorite = false;
			for (const auto& xp : expressions)
			{
				if (xp.find("{game:favorite}") != std::string::npos)
				{
					hasFavorite = true;
					break;
				}
			}
			if (hasFavorite)
				result = Utils::String::replace(result, "\xef\x80\x86 ", "");
		}
		return result;
	}

	enum class InputAction : uint8_t
	{
		None,
		Stop,
		Previous,
		Next,
		PreviousPage,
		NextPage
	};

	struct InputKeys
	{
		bool up;
		bool down;
		bool left;
		bool right;
		bool l2;
		bool r2;
		bool pageUp;
		bool pageDown;
		bool pageUpTo;
		bool pageDownTo;
	};

	inline InputAction inputAction(uint8_t kind, bool pressed, const InputKeys& keys)
	{
		if (pressed)
		{
			switch (static_cast<CarouselType>(kind))
			{
			case CarouselType::VERTICAL:
			case CarouselType::VERTICAL_WHEEL:
				if (keys.up || keys.l2)
					return InputAction::Previous;
				if (keys.down || keys.r2)
					return InputAction::Next;
				if (keys.pageDownTo)
					return InputAction::NextPage;
				if (keys.pageUpTo)
					return InputAction::PreviousPage;
				break;
			case CarouselType::HORIZONTAL:
			case CarouselType::HORIZONTAL_WHEEL:
			default:
				if (keys.left || keys.l2)
					return InputAction::Previous;
				if (keys.right || keys.r2)
					return InputAction::Next;
				if (keys.pageDownTo)
					return InputAction::NextPage;
				if (keys.pageUpTo)
					return InputAction::PreviousPage;
				break;
			}
		}
		else if (keys.left || keys.right || keys.up || keys.down || keys.pageDown || keys.pageUp || keys.l2 || keys.r2)
			return InputAction::Stop;
		return InputAction::None;
	}

	inline bool seenCursor(int start, int visible, int count, int cursor)
	{
		bool cursorUpdated = false;
		for (int i = 0, index = start; i < visible; i++, index = (index + 1) % count)
			cursorUpdated |= index == cursor;
		return cursorUpdated;
	}

	struct ThemeState
	{
		float rotationOrigin[2];
		uint8_t alignment;
		float transitionSpeed;
		uint8_t imageSource;
	};

	struct ThemeStrings
	{
		std::string scrollSound;
		std::string defaultTransition;
	};

	inline void applyTheme(const ThemeElement* elem, const std::string& view, const float own[2], const float screen[2],
	    EsCarouselOptions* options, ThemeState& state, ThemeStrings& strings)
	{
		float themeSize[2];
		es_carousel_theme_size(Utils::RustText::view(view), own, screen, themeSize);
		Vector2f size(themeSize[0], themeSize[1]);

		if (elem->has("type"))
			options->kind = es_carousel_kind(Utils::RustText::view(elem->get<std::string>("type")));
		if (elem->has("logoScale"))
			options->scale = elem->get<float>("logoScale");
		if (elem->has("logoSize"))
		{
			const Vector2f logo = elem->get<Vector2f>("logoSize") * size;
			std::copy_n(&logo.x(), 2, options->logo);
		}
		if (elem->has("logoPos"))
		{
			const Vector2f place = elem->get<Vector2f>("logoPos") * size;
			std::copy_n(&place.x(), 2, options->place);
		}
		if (elem->has("maxLogoCount"))
			options->shown = es_carousel_shown(elem->get<float>("maxLogoCount"));
		if (elem->has("logoRotation"))
			options->rotation = elem->get<float>("logoRotation");
		if (elem->has("logoRotationOrigin"))
		{
			const Vector2f origin = elem->get<Vector2f>("logoRotationOrigin");
			state.rotationOrigin[0] = origin.x();
			state.rotationOrigin[1] = origin.y();
		}
		if (elem->has("logoAlignment"))
			state.alignment = es_carousel_alignment(Utils::RustText::view(elem->get<std::string>("logoAlignment")));
		if (elem->has("color"))
			options->color = options->colorEnd = elem->get<unsigned int>("color");
		if (elem->has("colorEnd"))
			options->colorEnd = elem->get<unsigned int>("colorEnd");
		if (elem->has("gradientType"))
			options->isHorizontal = es_carousel_gradient_horizontal(Utils::RustText::view(elem->get<std::string>("gradientType")));
		if (elem->has("scrollSound"))
			strings.scrollSound = elem->get<std::string>("scrollSound");
		if (elem->has("defaultTransition"))
			strings.defaultTransition = elem->get<std::string>("defaultTransition");
		if (elem->has("transitionSpeed"))
			state.transitionSpeed = elem->get<float>("transitionSpeed");
		if (elem->has("minLogoOpacity"))
			options->minOpacity = elem->get<float>("minLogoOpacity");
		if (elem->has("scaledLogoSpacing"))
			options->scaledSpacing = elem->get<float>("scaledLogoSpacing");
		if (elem->has("imageSource"))
			state.imageSource = es_carousel_image_source(Utils::RustText::view(elem->get<std::string>("imageSource")));
	}

	// The logos as the old code saw them: a missing entry, or the storyboards it can select.
	struct FakeLogo
	{
		bool activate = false;
		bool deactivate = false;
		bool scroll = false;
		bool defaultStoryboard = false;
		std::string selected;
		std::vector<std::string> starts;

		bool has(const std::string& name) const
		{
			if (name == "activate")
				return activate;
			if (name == "deactivate")
				return deactivate;
			if (name == "scroll")
				return scroll;
			if (name.empty())
				return defaultStoryboard;
			return false;
		}

		bool select(const std::string& name)
		{
			if (!selected.empty() && selected == name)
				return true;
			if (!has(name))
				return false;
			selected = name;
			return true;
		}

		void deselect()
		{
			selected.clear();
		}

		void start()
		{
			starts.push_back(selected);
		}
	};

	struct FakeLogos
	{
		std::vector<std::unique_ptr<FakeLogo>> logos;
		std::vector<std::string> log;

		void add()
		{
			logos.push_back(std::make_unique<FakeLogo>());
		}

		void addMissing()
		{
			logos.push_back(nullptr);
		}

		FakeLogo* at(int index)
		{
			return logos[index].get();
		}

		bool select(int index, const std::string& name)
		{
			log.push_back("select " + std::to_string(index) + " " + (name.empty() ? "default" : name));
			FakeLogo* logo = at(index);
			if (!logo)
				return false;
			return logo->select(name);
		}

		void deselect(int index)
		{
			log.push_back("deselect " + std::to_string(index));
			if (FakeLogo* logo = at(index))
				logo->deselect();
		}

		void start(int index)
		{
			log.push_back("start " + std::to_string(index));
			if (FakeLogo* logo = at(index))
				logo->start();
		}
	};

	// The old CarouselComponent::onShow storyboard loops, copied line by line on fake logos.
	inline void oldShowLogos(FakeLogos& logos, int count, int cursor)
	{
		bool cursorStoryboardSet = false;

		if (cursor >= 0 && cursor < count)
		{
			FakeLogo* logo = logos.at(cursor);
			if (logo)
			{
				if (logos.select(cursor, "activate"))
				{
					logos.start(cursor);
					cursorStoryboardSet = true;
				}
				else if (logos.select(cursor, ""))
				{
					logos.start(cursor);
					cursorStoryboardSet = true;
				}
				else
					logos.deselect(cursor);
			}
		}

		for (int i = 0; i < count; i++)
		{
			if (cursorStoryboardSet && cursor == i)
				continue;

			if (!logos.at(i))
				continue;

			if (logos.select(i, "scroll") || logos.select(i, ""))
				logos.start(i);
		}
	}

	// The old CarouselComponent::onCursorChanged storyboard loops, copied line by line on fake logos.
	inline void oldCursorLogos(FakeLogos& logos, int count, int oldCursor, int cursor)
	{
		bool oldCursorHasStoryboard = false;

		if (oldCursor >= 0 && oldCursor < count)
		{
			FakeLogo* logo = logos.at(oldCursor);
			if (logo)
			{
				if (logos.select(oldCursor, "deactivate"))
				{
					logos.start(oldCursor);
					oldCursorHasStoryboard = true;
				}
				else
					logos.deselect(oldCursor);
			}
		}

		bool cursorHasStoryboard = false;

		if (cursor >= 0 && cursor < count)
		{
			FakeLogo* logo = logos.at(cursor);
			if (logo)
			{
				if (logos.select(cursor, "activate"))
				{
					logos.start(cursor);
					cursorHasStoryboard = true;
				}
				else
					logos.deselect(cursor);
			}
		}

		for (int i = 0; i < count; i++)
		{
			if ((cursorHasStoryboard && i == cursor) || (oldCursorHasStoryboard && i == oldCursor))
				continue;

			FakeLogo* logo = logos.at(i);
			if (logo && logos.select(i, "scroll"))
				logos.start(i);
		}
	}
}   // namespace OldCarouselComponent

#endif   // ES_RUST_TESTS_REFERENCE_OLD_CAROUSEL_COMPONENT_H
