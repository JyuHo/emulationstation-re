// The places of the names and of the values of the texts about a game, before the theme changes them
// (rust/es-utils/src/game_details.rs).

#include "DetailedContainer.h"

#include "es_rust_game_details.h"
#include "es_rust_ui_final_views.h"
#include "resources/Font.h"

#include <algorithm>
#include <array>

// Creates the label column for every metadata row, using the localized
// captions from the translation catalog.
void DetailedContainer::initMDLabels()
{
	const auto components = getMetaComponents();
	std::vector<float> heights;
	for (const auto& row : components)
	{
		row.label->setFont(Font::get(FONT_SIZE_SMALL));
		heights.push_back(row.label->getSize().y());
	}

	std::vector<std::array<float, 2>> places(components.size());
	es_game_label_places(&mParent->getSize()[0], heights.data(), reinterpret_cast<float(*)[2]>(places.data()), places.size());
	for (size_t i = 0; i < components.size(); i++)
	{
		components[i].label->setPosition(places[i][0], places[i][1]);
		components[i].label->setDefaultZIndex(40);
	}
}

// Creates the value components that sit next to the labels. Values are
// regular text components so themes can position them independently.
void DetailedContainer::initMDValues()
{
	const auto mSize = mParent->getSize();
	const std::shared_ptr<Font> defaultFont = Font::get(FONT_SIZE_SMALL);
	mRating.setSize(defaultFont->getHeight() * 5.0f, (float)defaultFont->getHeight());

	float bottom = 0.0f;
	for (const auto& row : getMetaComponents())
	{
		if (auto text = dynamic_cast<TextComponent*>(row.component))
			text->setFont(defaultFont);

		const float labelWidth = row.label->getSize().x();
		row.component->setPosition(row.label->getPosition() + Vector3f(labelWidth, 0, 0));
		row.component->setSize(es_game_value_width(&mSize[0], labelWidth), row.component->getSize().y());
		row.component->setDefaultZIndex(40);
		bottom = std::max(bottom, row.component->getPosition().y() + row.component->getSize().y());
	}

	const float descriptionY = es_final_description_y_after_metadata(bottom, mSize.y());
	mDescription.setPosition(mDescription.getPosition().x(), descriptionY);
	mDescription.setSize(mDescription.getSize().x(), mSize.y() - descriptionY);
}
