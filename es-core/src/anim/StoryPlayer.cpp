#include "anim/StoryPlayer.h"

#include "es_rust_storyboards.h"
#include "GuiComponent.h"
#include "PowerSaver.h"
#include "utils/RustText.h"

using Property = ThemeData::ThemeElement::Property;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	// The text of the result is the one of the property
	EsThemeValue toRust(const Property& property)
	{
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
		return value;
	}

	void read(void* component, EsText name, void* out, void (*take)(void* out, const EsThemeValue* value)) noexcept
	{
		const Property property = static_cast<GuiComponent*>(component)->getProperty(text(name));
		const EsThemeValue value = toRust(property);
		take(out, &value);
	}

	void write(void* component, EsText name, const EsThemeValue* value) noexcept
	{
		static_cast<GuiComponent*>(component)->setProperty(text(name), Property(*value));
	}

	void keepAwake(bool isPlaying) noexcept
	{
		if (isPlaying)
			PowerSaver::pause();
		else
			PowerSaver::resume();
	}
}   // namespace

void CloseStoryPlayer::operator()(const EsStoryPlayer* player) const
{
	es_story_player_free(player);
}

StoryPlayer makeStoryPlayer(const Storyboards& storyboards, const std::string& event, GuiComponent* component)
{
	const EsStoryActor actor{ component, read, write, keepAwake };
	return StoryPlayer(es_story_player_new(storyboards.get(), view(event), &actor));
}
