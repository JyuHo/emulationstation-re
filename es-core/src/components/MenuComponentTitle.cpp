#include "components/MenuComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "ThemeData.h"
#include "components/MenuScreen.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

void MenuComponent::setTitle(const std::string& title, const std::shared_ptr<Font>& font)
{
	mTitle->setText(Utils::String::toUpper(title));

	if (font != nullptr)
		mTitle->setFont(font);
}

// A title is either text with an optional subtitle, or an image that replaces
// the text; the header grid redistributes its two columns accordingly.
void MenuComponent::setTitleImage(const std::shared_ptr<ImageComponent>& titleImage, bool replaceTitle)
{
	if (titleImage == nullptr)
	{
		if (mTitleImage != nullptr)
		{
			mHeaderGrid->removeEntry(mTitleImage);
			mTitleImage = nullptr;
		}

		mHeaderGrid->setColWidthPerc(0, 1);
		mHeaderGrid->setColWidthPerc(1, 0);

		return;
	}

	mTitleImage = titleImage;
	mTitleImage->setPadding(getTitleHeight() * 0.15f);

	if (replaceTitle)
	{
		mTitleImage->setMaxSize(mSize.x() * 0.85f, getTitleHeight());

		mHeaderGrid->setColWidthPerc(0, 0);
		mHeaderGrid->setColWidthPerc(1, 1);
		mHeaderGrid->setEntry(mTitleImage, Vector2i(0, 0), false, false, Vector2i(2, 2));

		if (mTitle)
			mTitle->setVisible(false);

		if (mSubtitle)
			mSubtitle->setVisible(false);
	}
	else
	{
		float width = es_menu_width(menuScreen());
		float iw = getTitleHeight() / width;

		mTitleImage->setMaxSize(1.3f * iw * mSize.x(), getTitleHeight());

		mHeaderGrid->setColWidthPerc(0, 1 - iw);
		mHeaderGrid->setColWidthPerc(1, iw);
		mHeaderGrid->setEntry(mTitleImage, Vector2i(1, 0), false, false, Vector2i(1, 2));
	}

	updateSize();
}

// The subtitle shares the header grid with the title and adds its own height
// to the title; an empty value restores the single-row header.
void MenuComponent::setSubTitle(const std::string& text)
{
	if (text.empty())
	{
		if (mSubtitle != nullptr)
		{
			mHeaderGrid->removeEntry(mSubtitle);
			mSubtitle = nullptr;
		}

		mHeaderGrid->setRowHeightPerc(0, 1);
		mHeaderGrid->setRowHeightPerc(1, 0);

		return;
	}

	if (mSubtitle == nullptr)
	{
		const auto& theme = ThemeData::getMenuTheme();

		mSubtitle = std::make_shared<TextComponent>(mWindow,
		    Utils::String::toUpper(Utils::FileSystem::getFileName(text)),
		    theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);

		mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 1), false, true);
	}

	mSubtitle->setText(text);
	mSubtitle->setVerticalAlignment(Alignment::ALIGN_TOP);
	mSubtitle->setSize(Renderer::getScreenWidth() * 0.88f, 0);
	mSubtitle->setLineSpacing(1.1);

	mHeaderGrid->setRowHeightPerc(0, es_menu_title_part(menuScreen(), mTitle->getFont()->getLetterHeight(), mSubtitle->getSize().y()));

	if (mTitleImage != nullptr)
		setTitleImage(mTitleImage);

	updateSize();
}

float MenuComponent::getTitleHeight() const
{
	const float subtitle = mSubtitle ? mSubtitle->getSize().y() : 0;
	return es_menu_title(menuScreen(), mTitle->getFont()->getLetterHeight(), mSubtitle ? &subtitle : nullptr);
}

float MenuComponent::getHeaderGridHeight() const
{
	return mHeaderGrid->getRowHeight(0);
}
