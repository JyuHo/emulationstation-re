#include "guis/GuiThemeInstaller.h"

#include "LocaleES.h"
#include "Settings.h"
#include "ThemeData.h"
#include "components/WebImageComponent.h"
#include "math/Misc.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"

#define WINDOW_WIDTH (float)Math::min(Renderer::getScreenHeight() * 1.125f, Renderer::getScreenWidth() * 0.90f)

// Row of the themes page: state icon, name, author, size, date and URL, plus a preview when the
// theme has one. Pending and current themes change the icon and the text.
//////////////////////////////////////////////////////////////
// GuiBatoceraThemeEntry
//////////////////////////////////////////////////////////////

GuiBatoceraThemeEntry::GuiBatoceraThemeEntry(Window* window, BatoceraTheme& entry)
    : ComponentGrid(window, Vector2i(5, 4))
{
	mEntry = entry;

	const auto& theme = ThemeData::getMenuTheme();

	bool isInstalled = entry.isInstalled;

	mIsPending = ContentInstaller::IsInQueue(ContentInstaller::CONTENT_THEME_INSTALL, entry.name) || ContentInstaller::IsInQueue(ContentInstaller::CONTENT_THEME_UNINSTALL, entry.name);

	auto curr = Utils::String::toLower(Settings::getInstance()->getString("ThemeSet"));
	mIsCurrentTheme = curr == Utils::String::toLower(Utils::FileSystem::getFileName(entry.url)) || curr == Utils::String::toLower(entry.name);

	mImage = std::make_shared<TextComponent>(mWindow);
	mImage->setColor(theme->Text.color);
	mImage->setHorizontalAlignment(Alignment::ALIGN_CENTER);
	mImage->setVerticalAlignment(Alignment::ALIGN_TOP);
	mImage->setFont(theme->Text.font);
	mImage->setText(isInstalled ? _U("\uF058") : _U("\uF019"));
	mImage->setSize(theme->Text.font->getLetterHeight() * 1.5f, 0);

	mText = std::make_shared<TextComponent>(mWindow, Utils::String::replace(entry.name, "_", " "), theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);
	mText->setVerticalAlignment(ALIGN_TOP);

	std::string details = _U("\uf007  ") + entry.author;

	if (entry.size > 0)
		details += _U("  \uf019  ") + std::to_string(entry.size) + "Mb";

	if (!entry.lastUpdate.empty())
	{
		details += "\r\n";
		details += _U("\uf073  ") + entry.lastUpdate + "  ";
		for (int i = 0; i < entry.upToDate; i++)
			details += _U("\uf006 ");
	}

	details += "\r\n";
	details += _U("\uf0AC  ") + entry.url;

	if (mIsCurrentTheme)
		details = _U("\uf05A  ") + _("CURRENT THEME") + std::string("  ") + details;
	else if (mIsPending)
		details = _("CURRENTLY IN DOWNLOAD QUEUE");

	mSubstring = std::make_shared<TextComponent>(mWindow, details, theme->TextSmall.font, theme->Text.color);
	mSubstring->setOpacity(192);

	setEntry(mImage, Vector2i(0, 1), false, true);
	setEntry(mText, Vector2i(2, 1), false, true);
	setEntry(mSubstring, Vector2i(2, 2), false, true);

	float windowWidth = WINDOW_WIDTH;

	float itemHeight = (theme->Text.font->getHeight() + theme->TextSmall.font->getHeight() * 3) * 1.15f;
	itemHeight = Math::max(itemHeight, Renderer::getScreenHeight() * 0.132f);

	float refImageWidth = (itemHeight / windowWidth) * 1.7777f;   // 16:9
	refImageWidth = Math::min(refImageWidth, 0.24);

	setColWidthPerc(0, 42.0f / windowWidth, false);
	setColWidthPerc(1, 0.015f, false);
	setColWidthPerc(3, 0.002f, false);
	setColWidthPerc(4, refImageWidth, false);

	// long details make the row taller
	const float textWidth = 1.0f - 42.0f / windowWidth - 0.015f - 0.002f - refImageWidth;
	mSubstring->setSize(windowWidth * textWidth * 0.9f, 0);
	itemHeight = Math::max(itemHeight, mText->getSize().y() + mSubstring->getSize().y() + theme->TextSmall.font->getHeight() * 0.5f);

	setRowHeightPerc(0, (itemHeight - mText->getSize().y() - mSubstring->getSize().y()) / itemHeight / 2.0f, false);
	setRowHeightPerc(1, mText->getSize().y() / itemHeight, false);
	setRowHeightPerc(2, mSubstring->getSize().y() / itemHeight, false);

	if (mIsPending)
	{
		if (mIsCurrentTheme)
			mImage->setText(_U("\uF05E"));
		else
			mImage->setText(_U("\uF04B"));

		mImage->setOpacity(120);
		mText->setOpacity(150);
		mSubstring->setOpacity(120);
	}

	if (!mEntry.image.empty())
	{
		Vector2f maxSize(windowWidth * refImageWidth, itemHeight * 0.85f);

		mPreviewImage = std::make_shared<WebImageComponent>(window, 600);   // image expire after 10 minutes
		mPreviewImage->setImage(mEntry.image, false, maxSize);
		mPreviewImage->setMaxSize(maxSize);
		mPreviewImage->setRoundCorners(0.03f);

		setEntry(mPreviewImage, Vector2i(4, 0), false, false, Vector2i(1, 4));
	}

	setSize(Vector2f(0, itemHeight));
}

void GuiBatoceraThemeEntry::setColor(unsigned int color)
{
	mImage->setColor(color);
	mText->setColor(color);
	mSubstring->setColor(color);
}

void GuiBatoceraThemeEntry::update(int deltaTime)
{
	ComponentGrid::update(deltaTime);

	if (mImage != nullptr)
		mImage->update(deltaTime);
}