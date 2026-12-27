#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	// A missing textlist element means the theme does not style this component;
	// the defaults set by the constructor remain in place.
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "textlist");
	if (!elem)
		return;

	mScrollbar.fromTheme(theme, view, element, "textlist");

	if (elem)
	{
		auto itemTemplate = std::find_if(elem->children.cbegin(), elem->children.cend(), [](const std::pair<std::string, ThemeData::ThemeElement> ss)
		    { return ss.first == "itemTemplate"; });
		if (itemTemplate != elem->children.cend())
		{
			mItemTemplate = itemTemplate->second;
			mOptions->hasTemplates = !mItemTemplate.type.empty();
		}
	}

	// Colors, alignment and layout are refreshed independently when the theme
	// reload reports only some properties as changed.
	using namespace ThemeFlags;
	if (properties & COLOR)
	{
		if (elem->has("selectorColor"))
		{
			setSelectorColor(elem->get<unsigned int>("selectorColor"));
			setSelectorColorEnd(elem->get<unsigned int>("selectorColor"));
		}
		if (elem->has("selectorColorEnd"))
			setSelectorColorEnd(elem->get<unsigned int>("selectorColorEnd"));
		if (elem->has("selectorGradientType"))
			setSelectorColorGradientHorizontal(elem->get<std::string>("selectorGradientType").compare("horizontal"));
		if (elem->has("selectedColor"))
			setSelectedColor(elem->get<unsigned int>("selectedColor"));
		if (elem->has("primaryColor"))
			setColor(0, elem->get<unsigned int>("primaryColor"));
		if (elem->has("secondaryColor"))
			setColor(1, elem->get<unsigned int>("secondaryColor"));
		if (elem->has("extraTextColor"))
			setBonusTextColor(elem->get<unsigned int>("extraTextColor"));
		if (elem->has("extraTextSelectedColor"))
			setBonusSelectedTextColor(elem->get<unsigned int>("extraTextSelectedColor"));

		if (elem->has("glowColor"))
			mGlowColor = elem->get<unsigned int>("glowColor");
		else
			mGlowColor = 0;

		if (elem->has("glowSize"))
			mGlowSize = (int)elem->get<float>("glowSize");

		if (elem->has("glowOffset"))
			mGlowOffset = elem->get<Vector2f>("glowOffset");
	}

	setFont(Font::getFromTheme(elem, properties, mFont));
	setSelectorHeight(mOptions->letters * mOptions->lineSpacing);

	if (properties & SOUND && elem->has("scrollSound"))
		mScrollSound = elem->get<std::string>("scrollSound");

	// Alignment also controls the horizontal margin, relative to the parent.
	if (properties & ALIGNMENT)
	{
		if (elem->has("alignment"))
		{
			const std::string& str = elem->get<std::string>("alignment");
			if (str == "left")
				setAlignment(ALIGN_LEFT);
			else if (str == "center")
				setAlignment(ALIGN_CENTER);
			else if (str == "right")
				setAlignment(ALIGN_RIGHT);
			else
				LOG(LogError) << "Unknown TextListComponent alignment \"" << str << "\"!";
		}

		if (elem->has("horizontalMargin"))
			mOptions->margin = elem->get<float>("horizontalMargin") * (this->getParent() ? this->getParent()->getSize().x() : (float)Renderer::getScreenWidth());
	}

	if (properties & FORCE_UPPERCASE && elem->has("forceUppercase"))
		setUppercase(elem->get<bool>("forceUppercase"));

	// Line count and selector geometry are tied to the font metrics.
	if (properties & LINE_SPACING)
	{
		if (elem->has("lines"))
		{
			mOptions->lines = (int)elem->get<float>("lines");
			if (mOptions->lines > 0)
				setSelectorHeight(mSize.y() / mOptions->lines);
		}
		else
			mOptions->lines = -1;

		if (elem->has("lineSpacing"))
			setLineSpacing(elem->get<float>("lineSpacing"));

		if (elem->has("selectorHeight"))
			setSelectorHeight(elem->get<float>("selectorHeight") * Renderer::getScreenHeight());

		if (elem->has("selectorOffsetY"))
		{
			float scale = this->getParent() ? this->getParent()->getSize().y() : (float)Renderer::getScreenHeight();
			setSelectorOffsetY(elem->get<float>("selectorOffsetY") * scale);
		}
		else
			setSelectorOffsetY(0.0);
	}

	// A selector image replaces the gradient rectangle when the theme provides
	// one; otherwise any previous image is cleared.
	if (elem->has("selectorImagePath"))
	{
		std::string path = elem->get<std::string>("selectorImagePath");
		bool tile = elem->has("selectorImageTile") && elem->get<bool>("selectorImageTile");
		mSelectorImage.setImage(path, tile);
		mSelectorImage.setSize(mSize.x(), mOptions->selectorHeight);
		mSelectorImage.setColorShift(mOptions->selector);
		mSelectorImage.setColorShiftEnd(mOptions->selectorEnd);
	}
	else
	{
		mSelectorImage.setImage("");
	}
}
