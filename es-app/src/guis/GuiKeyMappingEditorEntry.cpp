#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/GuiKeyMappingEditorMetrics.h"
#include "LocaleES.h"
#include "ThemeData.h"

// The row lays out its icons, labels and description on a single line. The
// column widths are fractions of WINDOW_WIDTH so the target and description
// columns line up across every row.
GuiKeyMappingEditorEntry::GuiKeyMappingEditorEntry(Window* window, const KeyMappingEditorSigns& signs, const KeyMappingFile::KeyMapping& mapping)
    : ComponentGrid(window, Vector2i(signs.pictures.size() < 2 ? 5 : 6, 1))
{
	const auto& theme = ThemeData::getMenuTheme();

	mImage = std::make_shared<ImageComponent>(mWindow);
	mImage->setColor(theme->Text.color);
	mImage->setImage(signs.pictures.front());

	if (signs.pictures.size() > 1)
	{
		mImageCombi = std::make_shared<ImageComponent>(mWindow);
		mImageCombi->setColor(theme->Text.color);
		mImageCombi->setImage(signs.pictures.back());
	}

	mText = std::make_shared<TextComponent>(mWindow, signs.label, theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);

	mTargetText = std::make_shared<TextComponent>(mWindow, mapping.toTargetString(), theme->Text.font, theme->Text.color);
	mTargetText->setLineSpacing(1.5);

	mDescription = std::make_shared<TextComponent>(mWindow, mapping.description.empty() ? "" : std::string(_U("\uF05A  ")) + pgettext("keys_files", mapping.description.c_str()), theme->Text.font, theme->Text.color);
	mDescription->setLineSpacing(1.5);

	setEntry(mImage, Vector2i(0, 0), false, true);

	// A combination inserts a narrow column for its second icon and shifts the
	// labels one column to the right.
	if (mImageCombi != nullptr)
	{
		setEntry(mImageCombi, Vector2i(1, 0), false, true);
		setEntry(mText, Vector2i(3, 0), false, true);
		setEntry(mTargetText, Vector2i(4, 0), false, true);
		setEntry(mDescription, Vector2i(5, 0), false, true);
	}
	else
	{
		setEntry(mText, Vector2i(2, 0), false, true);
		setEntry(mTargetText, Vector2i(3, 0), false, true);
		setEntry(mDescription, Vector2i(4, 0), false, true);
	}

	layoutColumns();
}

void GuiKeyMappingEditorEntry::setColor(unsigned int color)
{
	mImage->setColor(color);

	if (mImageCombi)
		mImageCombi->setColor(color);

	mText->setColor(color);
	mTargetText->setColor(color);
	mDescription->setColor(color);
}
