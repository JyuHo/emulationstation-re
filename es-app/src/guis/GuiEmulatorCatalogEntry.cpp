// One row of the emulator catalog: state icon, name, details, and the logo on the right. The logo
// column is always reserved, and a gamepad placeholder keeps the lines aligned without one.
#include "guis/GuiEmulatorCatalog.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "components/WebImageComponent.h"
#include "math/Misc.h"

#include <string>

using namespace catalog;

#define WINDOW_WIDTH (float)Math::min(Renderer::getScreenHeight() * 1.125f, Renderer::getScreenWidth() * 0.90f)

//////////////////////////////////////////////////////////////
// GuiEmulatorCatalogEntry
//////////////////////////////////////////////////////////////

GuiEmulatorCatalogEntry::GuiEmulatorCatalogEntry(Window* window, const std::string& title, const std::string& details, const std::string& logo, State state, bool pending)
    : ComponentGrid(window, Vector2i(5, 4))
{
	const auto& theme = ThemeData::getMenuTheme();

	std::string icon;
	switch (state)
	{
	case State::Installed:
		icon = _U("");
		break;   // check
	case State::UpdateAvailable:
		icon = _U("");
		break;   // refresh
	case State::System:
		icon = _U("");
		break;   // info
	default:
		icon = _U("");
		break;   // download
	}

	if (pending)
		icon = _U("");

	mIcon = std::make_shared<TextComponent>(mWindow);
	mIcon->setColor(theme->Text.color);
	mIcon->setHorizontalAlignment(Alignment::ALIGN_CENTER);
	mIcon->setVerticalAlignment(Alignment::ALIGN_TOP);
	mIcon->setFont(theme->Text.font);
	mIcon->setText(icon);
	mIcon->setSize(theme->Text.font->getLetterHeight() * 1.5f, 0);

	mText = std::make_shared<TextComponent>(mWindow, title, theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);
	mText->setVerticalAlignment(ALIGN_TOP);

	mDetails = std::make_shared<TextComponent>(mWindow, details, theme->TextSmall.font, theme->Text.color);
	mDetails->setOpacity(192);

	setEntry(mIcon, Vector2i(0, 1), false, true);
	setEntry(mText, Vector2i(2, 1), false, true);
	setEntry(mDetails, Vector2i(2, 2), false, true);

	float windowWidth = WINDOW_WIDTH;

	float itemHeight = (theme->Text.font->getHeight() + theme->TextSmall.font->getHeight() * 3) * 1.15f;
	itemHeight = Math::max(itemHeight, Renderer::getScreenHeight() * 0.132f);

	// Logos are square-ish icons, unlike the 16:9 theme previews. The column is always reserved,
	// with or without a logo: a column at 0% is an automatic one in ComponentGrid, so leaving it
	// at 0 made the text column share its width with the empty ones and the details wrap.
	float logoWidth = Math::min((itemHeight / windowWidth), 0.24f);

	const float iconColWidth = 42.0f / windowWidth;
	const float spacingColWidth = 0.015f;
	const float logoSpacingColWidth = 0.01f;
	const float textColWidth = 1.0f - iconColWidth - spacingColWidth - logoSpacingColWidth - logoWidth;

	setColWidthPerc(0, iconColWidth, false);
	setColWidthPerc(1, spacingColWidth, false);
	setColWidthPerc(2, textColWidth, false);
	setColWidthPerc(3, logoSpacingColWidth, false);
	setColWidthPerc(4, logoWidth, false);

	// Measure the details at the width they will really have, so a long description that wraps
	// makes the line taller instead of spilling over the title and the next line
	mDetails->setSize(windowWidth * textColWidth * 0.9f, 0);

	const float textHeight = mText->getSize().y() + mDetails->getSize().y();
	itemHeight = Math::max(itemHeight, textHeight + theme->TextSmall.font->getHeight() * 0.5f);

	setRowHeightPerc(0, (itemHeight - textHeight) / itemHeight / 2.0f, false);
	setRowHeightPerc(1, mText->getSize().y() / itemHeight, false);
	setRowHeightPerc(2, mDetails->getSize().y() / itemHeight, false);
	setRowHeightPerc(3, (itemHeight - textHeight) / itemHeight / 2.0f, false);

	if (pending)
	{
		mIcon->setOpacity(120);
		mText->setOpacity(150);
		mDetails->setOpacity(120);
	}

	if (!logo.empty())
	{
		Vector2f maxSize(windowWidth * logoWidth * 0.85f, itemHeight * 0.75f);

		auto image = std::make_shared<WebImageComponent>(window, 86400);   // logos rarely change: keep them a day
		image->setImage(logo, false, maxSize);
		image->setMaxSize(maxSize);
		mLogo = image;

		setEntry(mLogo, Vector2i(4, 0), false, false, Vector2i(1, 4));
	}
	else
	{
		// No logo: a dimmed gamepad in its place, so every line has the same layout
		mPlaceholder = std::make_shared<TextComponent>(mWindow, _U("\uf11b"), Font::get(FONT_SIZE_LARGE), theme->Text.color);
		mPlaceholder->setHorizontalAlignment(ALIGN_CENTER);
		mPlaceholder->setVerticalAlignment(ALIGN_CENTER);
		mPlaceholder->setOpacity(pending ? 40 : 70);

		setEntry(mPlaceholder, Vector2i(4, 0), false, true, Vector2i(1, 4));
	}

	setSize(Vector2f(0, itemHeight));
}

void GuiEmulatorCatalogEntry::setColor(unsigned int color)
{
	mIcon->setColor(color);
	mText->setColor(color);
	mDetails->setColor(color);
	if (mPlaceholder)
		mPlaceholder->setColor(color);
}
