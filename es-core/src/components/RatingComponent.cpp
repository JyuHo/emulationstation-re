#include "components/RatingComponent.h"

#include "es_rust_widget.h"
#include "math/Misc.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "InputConfig.h"

#include <sstream>

RatingComponent::RatingComponent(Window* window)
    : RustThemeComponent(window)
{
	es_rating_init(state());
	mSize = Vector2f(320, 64);
}

void RatingComponent::setValue(const std::string& value)
{
	es_rating_set_value(state(), Utils::String::toFloat(value));
}

std::string RatingComponent::getValue() const
{
	// std::to_string can write a comma, with the locale of the user
	std::stringstream text;
	text << es_rating_value(state());
	return text.str();
}

void RatingComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	es_rating_fit(state());

	const auto height = static_cast<size_t>(Math::round(mSize.y()));
	for (const auto& texture : mTextures)
		if (texture != nullptr && mSize.y() > 0)
			texture->rasterizeAt(height, height);
}

// The pictures of ES are only read when they are seen, if the theme has none
bool RatingComponent::bindTexture(int number)
{
	static constexpr const char* const STARS[] = { ":/star_filled.svg", ":/star_unfilled.svg" };
	auto& texture = mTextures[number];
	if (texture == nullptr)
		texture = TextureResource::get(STARS[number], true, true);

	return texture != nullptr && texture->bind();
}

bool RatingComponent::input(InputConfig* config, Input input)
{
	if (config->isMappedTo(BUTTON_OK, input) && input.value != 0)
		es_rating_press(state());

	return GuiComponent::input(config, input);
}

void RatingComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "rating");
	if (!elem)
		return;

	bool isChanged = false;
	if (properties & ThemeFlags::PATH)
	{
		static constexpr const char* const PATHS[] = { "filledPath", "unfilledPath" };
		for (int i = 0; i < 2; ++i)
		{
			if (!elem->has(PATHS[i]))
				continue;

			mTextures[i] = TextureResource::get(elem->get<std::string>(PATHS[i]), true, true);
			isChanged = true;
		}
	}

	if (properties & ThemeFlags::COLOR)
	{
		setFromTheme(*elem, { "color", "unfilledColor" });
		if (!elem->has("unfilledColor"))
			es_rating_use_one_color(state());
	}

	if (properties & ThemeFlags::ALIGNMENT)
		setFromTheme(*elem, { "horizontalAlignment" });

	setFromTheme(*elem, { "value" });

	if (isChanged)
		onSizeChanged();
}

std::vector<HelpPrompt> RatingComponent::getHelpPrompts()
{
	return { HelpPrompt(BUTTON_OK, "add star") };
}
