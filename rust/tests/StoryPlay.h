#pragma once
// Plays a storyboard with the C++ code or in Rust, always with the same made-up component and the same actions, and
// writes all that the component receives.

#include "es_rust_storyboards.h"
#include "reference/OldStoryboard.h"
#include "utils/RustText.h"

#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace StoryPlay
{
	using Property = ThemeElement::Property;

	using Utils::RustText::text;
	using Utils::RustText::view;

	inline std::string number(double value)
	{
		char text[64];
		std::snprintf(text, sizeof(text), "%a", static_cast<float>(value));   // what a color leaves in a number is too small
		return text;
	}

	inline std::string describe(const Property& property)
	{
		switch (property.type)
		{
		case Property::String:
			return "text " + property.s;
		case Property::Int:
			return "color " + std::to_string(property.i);
		case Property::Float:
			return "number " + number(property.f);
		case Property::Bool:
			return property.b ? "true" : "false";
		case Property::Pair:
			return "pair " + number(property.v.x()) + " " + number(property.v.y());
		case Property::Rect:
			return "area " + number(property.r.x()) + " " + number(property.r.y()) + " " + number(property.r.z()) + " " + number(property.r.w());
		case Property::Unknown:
			break;
		}
		return "none";
	}

	// The values that are of another kind than the animation count as nothing: the bits that the C++ code would read are 0
	inline Property madeUp(const std::string& name)
	{
		const size_t size = name.size();
		Property nothing;
		nothing.type = Property::Unknown;
		if (name == "sound")
			return std::string("before.wav");
		if (name == "color" || name == "colorEnd" || name == "backgroundColor")
			return 0x12345600u;
		if (name == "pos" || name == "size" || name == "cornerSize" || name == "logoSize")
			return Vector2f(0.25f, static_cast<float>(size));
		if (name == "padding" || name == "clipRect")
			return Vector4f(1.0f, 2.0f, 3.0f, 0.5f);
		if (name == "path" || name == "text" || name == "default")
			return "/old/" + name;
		if (name == "visible" || name == "animate")
			return false;
		return size % 4 == 0 ? nothing : Property(static_cast<float>(size) / 4.0f);
	}

	class Component : public OldActor
	{
	  public:
		Property getProperty(const std::string& name) override
		{
			const auto it = mValues.find(name);
			return it != mValues.cend() ? it->second : madeUp(name);
		}

		void setProperty(const std::string& name, const Property& value) override
		{
			if (value.type == Property::Unknown)   // changes nothing
				return;
			mValues.insert_or_assign(name, value);
			log += name + "=" + describe(value) + ";";
		}

		std::string log;

	  private:
		std::map<std::string, Property> mValues;
	};

	class OldPlayer
	{
	  public:
		OldPlayer(ThemeStoryboard& storyboard, Component& component)
		    : mPlayer(&component, &storyboard) {}

		void start() { mPlayer.reset(); }
		void stop() { mPlayer.stop(); }
		void pause() { mPlayer.pause(); }
		void forget() { mPlayer.clearInitialProperties(); }
		void enable(const std::string& name, bool isEnabled) { mPlayer.enableProperty(name, isEnabled); }
		bool update(int elapsed) { return mPlayer.update(elapsed); }
		bool isPlaying() { return mPlayer.isRunning(); }
		bool isEnding() { return mPlayer.hasPendingAnimations(); }

	  private:
		StoryboardAnimator mPlayer;
	};

	class NewPlayer
	{
	  public:
		NewPlayer(const EsStoryboards* storyboards, const std::string& event, Component& component)
		{
			const EsStoryActor actor{ &component, read, write, keepAwake };
			mPlayer = es_story_player_new(storyboards, view(event), &actor);
			current() = &component;
		}
		~NewPlayer() { es_story_player_free(mPlayer); }
		NewPlayer(const NewPlayer&) = delete;
		NewPlayer& operator=(const NewPlayer&) = delete;

		void start() { es_story_player_start(mPlayer); }
		void stop() { es_story_player_stop(mPlayer); }
		void pause() { es_story_player_pause(mPlayer); }
		void forget() { es_story_player_forget_initial(mPlayer); }
		void enable(const std::string& name, bool isEnabled) { es_story_player_enable(mPlayer, view(name), isEnabled); }
		bool update(int elapsed) { return es_story_player_update(mPlayer, elapsed); }
		bool isPlaying() { return es_story_player_is_playing(mPlayer); }
		bool isEnding() { return es_story_player_is_ending(mPlayer); }

	  private:
		static Component*& current()
		{
			static Component* component = nullptr;
			return component;
		}

		static void read(void* component, EsText name, void* out, void (*take)(void* out, const EsThemeValue* value)) noexcept
		{
			const Property property = static_cast<Component*>(component)->getProperty(text(name));
			EsThemeValue value{};
			switch (property.type)
			{
			case Property::String:
				value.kind = ES_THEME_TEXT;
				value.text = view(property.s);
				break;
			case Property::Int:
				value.kind = ES_THEME_COLOR;
				value.color = property.i;
				break;
			case Property::Float:
				value.kind = ES_THEME_FLOAT;
				value.number = property.f;
				break;
			case Property::Bool:
				value.kind = ES_THEME_BOOL;
				value.isTrue = property.b;
				break;
			case Property::Pair:
				value.kind = ES_THEME_PAIR;
				value.numbers[0] = property.v.x();
				value.numbers[1] = property.v.y();
				break;
			case Property::Rect:
				value.kind = ES_THEME_RECT;
				for (int i = 0; i < 4; ++i)
					value.numbers[i] = property.r[i];
				break;
			case Property::Unknown:
				break;
			}
			take(out, &value);
		}

		static void write(void* component, EsText name, const EsThemeValue* value) noexcept
		{
			static_cast<Component*>(component)->setProperty(text(name), Property(*value));
		}

		static void keepAwake(bool isPlaying) noexcept
		{
			current()->awake += isPlaying ? 1 : -1;
		}

		const EsStoryPlayer* mPlayer;
	};

	// The same actions for the same seed
	template <typename Player>
	std::string play(Player& player, Component& component, unsigned int seed)
	{
		static const std::vector<std::string> NAMES{ "pos", "color", "x", "sound", "path", "opacity", "visible" };
		static const int TIMES[] = { 0, 1, 5, 16, 16, 33, 100, 250, 500, 501 };
		std::mt19937 random(seed);
		if (random() % 8 != 0)
			player.start();
		for (int i = 0; i < 40; ++i)
		{
			const unsigned int action = random() % 40;
			const std::string& name = NAMES[random() % NAMES.size()];
			const int elapsed = TIMES[random() % std::size(TIMES)];
			bool isOn = true;
			if (action < 2)
				player.start();
			else if (action == 2)
				player.stop();
			else if (action == 3)
				player.pause();
			else if (action == 4)
				player.forget();
			else if (action < 7)
				player.enable(name, action == 5);
			else
				isOn = player.update(elapsed);
			component.log += std::string(isOn ? "" : "over ") + (player.isPlaying() ? "plays " : "") + (player.isEnding() ? "ends " : "") + std::to_string(component.awake) + "|";
		}
		return component.log;
	}

	// What the expressions of the themes read: all is true, or nothing is
	inline EsBinder makeBinder(bool& isTrue)
	{
		static const EsBindingObjects OBJECTS{
			.kind = [](void*, void* out, EsAppend append)
			{ append(out, reinterpret_cast<const uint8_t*>("game"), 4); },
			.parent = [](void*) -> void*
			{ return nullptr; },
			.property = [](void* object, EsText, EsBindingProperty* property, void*, EsAppend)
			{ property->kind = ES_BINDING_BOOL; property->isTrue = *static_cast<bool*>(object); },
			.word = [](uint8_t word, void* out, EsAppend append)
			{ append(out, reinterpret_cast<const uint8_t*>(word == 0 ? "yes" : "no"), word == 0 ? 3 : 2); },
			.call = [](void*, EsText, const EsText*, size_t, void*, EsAppend)
			{ return false; }
		};
		return { &OBJECTS, &isTrue, &isTrue, &isTrue, false };
	}
}   // namespace StoryPlay
