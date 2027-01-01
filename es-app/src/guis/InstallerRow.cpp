#include "guis/InstallerRow.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "components/WebImageComponent.h"
#include "es_rust_ui_layout.h"
#include "math/Misc.h"

#include <algorithm>

static constexpr int PREVIEW_TIME = 600;   // how long a picture is kept, in seconds
static constexpr int LOGO_TIME = 86400;

// Everything it shows is given to it: the texts, the icon and the address of the picture
InstallerRow::InstallerRow(Window* window, EsInstallKind kind, const InstallerItem& item)
    : ComponentGrid(window, Vector2i(5, 4))
{
	const auto& theme = ThemeData::getMenuTheme();

	mSign = std::make_shared<TextComponent>(mWindow, item.sign, theme->Text.font, theme->Text.color, ALIGN_CENTER);
	mSign->setVerticalAlignment(ALIGN_TOP);
	mSign->setSize(theme->Text.font->getLetterHeight() * 1.5f, 0);

	mTitle = std::make_shared<TextComponent>(mWindow, item.title, theme->Text.font, theme->Text.color);
	mTitle->setLineSpacing(1.5);
	mTitle->setVerticalAlignment(ALIGN_TOP);

	mDetails = std::make_shared<TextComponent>(mWindow, item.details, theme->TextSmall.font, theme->Text.color);
	mDetails->setOpacity(192);

	setEntry(mSign, Vector2i(0, 1), false, true);
	setEntry(mTitle, Vector2i(2, 1), false, true);
	setEntry(mDetails, Vector2i(2, 2), false, true);

	if (item.isPending)
	{
		mSign->setOpacity(120);
		mTitle->setOpacity(150);
		mDetails->setOpacity(120);
	}

	place(kind, item);
}

void InstallerRow::place(EsInstallKind kind, const InstallerItem& item)
{
	const auto& theme = ThemeData::getMenuTheme();
	const float screenWidth = Renderer::getScreenWidth();
	const float screenHeight = Renderer::getScreenHeight();
	const EsInstallSizes sizes = { es_ui_wide_dialog_width(screenWidth, screenHeight), screenHeight, theme->Text.font->getHeight(), theme->TextSmall.font->getHeight() };

	// the icon, a space, the texts, a space and the picture
	const EsInstallColumns columns = es_installer_columns(kind, &sizes);
	for (int column = 0; column < 5; ++column)
		setColWidthPerc(column, columns.widths[column], false);

	// at the width that they really have: a long description takes more lines
	mDetails->setSize(columns.detailsWidth, 0);

	// a space, the title, the details and a space
	const EsInstallLines lines = es_installer_lines(kind, &sizes, mTitle->getSize().y(), mDetails->getSize().y());
	for (int line = 0; line < 4; ++line)
		if (lines.heights[line] != 0)
			setRowHeightPerc(line, lines.heights[line], false);

	if (!item.picture.empty())
		addPicture(item.picture, kind == EsInstallKind::Theme ? PREVIEW_TIME : LOGO_TIME, Vector2f(columns.pictureWidth, lines.pictureHeight));
	else if (kind == EsInstallKind::Program)
	{
		mPlaceholder = std::make_shared<TextComponent>(mWindow, _U("\uf11b"), Font::get(FONT_SIZE_LARGE), theme->Text.color, ALIGN_CENTER);
		mPlaceholder->setVerticalAlignment(ALIGN_CENTER);
		mPlaceholder->setOpacity(item.isPending ? 40 : 70);
		setEntry(mPlaceholder, Vector2i(4, 0), false, true, Vector2i(1, 4));
	}

	if (kind == EsInstallKind::Theme && mPicture != nullptr)
		mPicture->setRoundCorners(0.03f);

	setSize(Vector2f(0, lines.height));
}

// It is downloaded, then kept for some time
void InstallerRow::addPicture(const std::string& address, int cacheTime, const Vector2f& size)
{
	mPicture = std::make_shared<WebImageComponent>(mWindow, cacheTime);
	mPicture->setImage(address, false, size);
	mPicture->setMaxSize(size);
	setEntry(mPicture, Vector2i(4, 0), false, false, Vector2i(1, 4));
}

void InstallerRow::setColor(unsigned int color)
{
	mSign->setColor(color);
	mTitle->setColor(color);
	mDetails->setColor(color);
	if (mPlaceholder != nullptr)
		mPlaceholder->setColor(color);
}
