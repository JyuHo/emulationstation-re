// Scraper search screen: the layout of the result list, the image and the metadata pane, and the
// input and render plumbing; the search, its results and its polling have their own files.
#include "components/ScraperSearchComponent.h"

#include "components/ComponentList.h"
#include "components/DateTimeEditComponent.h"
#include "components/ImageComponent.h"
#include "components/MultiLineMenuEntry.h"
#include "components/RatingComponent.h"
#include "components/TextComponent.h"
#include "components/WebImageComponent.h"
#include "LocaleES.h"
#include "es_rust_scraper_search.h"
#include "resources/Font.h"
#include "utils/StringUtil.h"

#include <string>

ScraperSearchComponent::ScraperSearchComponent(Window* window) : GuiComponent(window),
	mGrid(window, Vector2i(5, 5)), mBusyAnim(window)
{
	mState = es_scraper_search_new();

	auto theme = ThemeData::getMenuTheme();
	auto font = theme->TextSmall.font; // this gets replaced in onSizeChanged() so its just a placeholder
	const unsigned int mdColor = theme->Text.color;
	const unsigned int mdLblColor = theme->TextSmall.color;

	mBusyAnim.setText(_("Searching"));

	addChild(&mGrid);

	// left spacer (empty component, needed for borders)
	mGrid.setEntry(std::make_shared<GuiComponent>(mWindow), Vector2i(1, 0), false, false, Vector2i(1, 6), GridFlags::BORDER_TOP);

	mResultName = std::make_shared<TextComponent>(mWindow, "Result name", theme->Text.font, theme->Text.color);

	mResultThumbnail = std::make_shared<WebImageComponent>(mWindow, 86400); // 24 hours
	mResultThumbnail->setAllowFading(false);	
	mResultThumbnail->setIsLinear(true);
	mResultThumbnail->setOnImageLoaded([this]() { mGrid.onSizeChanged(); });

	mGrid.setEntry(mResultThumbnail, Vector2i(EsLocale::isRTL() ? 3 : 2, 1), false, false);

	mResultDesc = std::make_shared<TextComponent>(mWindow, "Result desc", theme->TextSmall.font, theme->Text.color);	
	mResultDesc->setVerticalAlignment(Alignment::ALIGN_TOP);
	mResultDesc->setAutoScroll(TextComponent::AutoScrollType::VERTICAL);

	mMD_Rating = std::make_shared<RatingComponent>(mWindow);
	mMD_ReleaseDate = std::make_shared<DateTimeEditComponent>(mWindow); mMD_ReleaseDate->setColor(mdColor);
	mMD_Developer = std::make_shared<TextComponent>(mWindow, "", font, mdColor);
	mMD_Publisher = std::make_shared<TextComponent>(mWindow, "", font, mdColor);
	mMD_Genre = std::make_shared<TextComponent>(mWindow, "", font, mdColor);
	mMD_Players = std::make_shared<TextComponent>(mWindow, "", font, mdColor);

	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Publisher") + ":"), font, mdLblColor), mMD_Publisher));
	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Developer") + ":"), font, mdLblColor), mMD_Developer));
	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Genre") + ":"), font, mdLblColor), mMD_Genre));
	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Players") + ":"), font, mdLblColor), mMD_Players));
	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Released") + ":"), font, mdLblColor), mMD_ReleaseDate));
	mMD_Pairs.push_back(MetaDataPair(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Rating") + ":"), font, mdLblColor), mMD_Rating, false));

	for (const auto& pair : mMD_Pairs)
	{
		pair.first->setVisible(false);
		pair.second->setVisible(false);
	}

	mMD_Grid = std::make_shared<ComponentGrid>(mWindow, Vector2i(2, (int)mMD_Pairs.size() * 2)); //  - 1

	unsigned int i = 0;
	for (auto it = mMD_Pairs.cbegin(); it != mMD_Pairs.cend(); it++)
	{
	  if(EsLocale::isRTL()) {
	    mMD_Grid->setEntry(it->first, Vector2i(1, i), false, true);
	    mMD_Grid->setEntry(it->second, Vector2i(0, i), false, it->resize);
	  } else {
	    mMD_Grid->setEntry(it->first, Vector2i(0, i), false, true);
	    mMD_Grid->setEntry(it->second, Vector2i(1, i), false, it->resize);
	  }
	    i += 2;
	}

	mGrid.setEntry(mMD_Grid, Vector2i(EsLocale::isRTL() ? 2 : 3, 1), false, false);

	mResultList = std::make_shared<ComponentList>(mWindow);
	mResultList->setCursorChangedCallback([this](CursorState state)
	    { if (!es_scraper_search_is_blocked(mState) && state == CURSOR_STOPPED) updateInfoPane(); });

	updateViewStyle();
}

ScraperSearchComponent::~ScraperSearchComponent()
{
	for (auto scrapper : mScrapEngines)
		delete scrapper;

	es_scraper_search_free(mState);
}

void ScraperSearchComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mGrid.setSize(mSize);

	if (mSize.x() == 0 || mSize.y() == 0)
		return;

	mGrid.setColWidthPerc(1, 0.02f);
	mGrid.setColWidthPerc(2, 0.24f);
	mGrid.setColWidthPerc(3, 0.24f);
	mGrid.setColWidthPerc(4, 0.02f);

	mGrid.setRowHeightPerc(0, 0.05f); // hide name but do padding
	mGrid.setRowHeightPerc(1, 0.50f);
	mGrid.setRowHeightPerc(2, 0.05f);		
	// 3 is desc
	mGrid.setRowHeightPerc(4, 0.05f);

	const float boxartCellScale = 0.9f;

	// limit thumbnail size using setMaxHeight - we do this instead of letting mGrid call setSize because it maintains the aspect ratio
	// we also pad a little so it doesn't rub up against the metadata labels
	mResultThumbnail->setMaxSize(mGrid.getColWidth(2) * boxartCellScale, mGrid.getRowHeight(1));

	// metadata
	resizeMetadata();

	mGrid.onSizeChanged();

	mBusyAnim.setSize(mSize);
}

void ScraperSearchComponent::resizeMetadata()
{
	mMD_Grid->setSize(mGrid.getColWidth(3), mGrid.getRowHeight(1));
	if (mMD_Grid->getSize().y() > mMD_Pairs.size())
	{
		auto font = ThemeData::getMenuTheme()->TextSmall.font;

		float maxLblWidth = 0;
		for (auto it = mMD_Pairs.cbegin(); it != mMD_Pairs.cend(); it++)
		{
			it->first->setFont(font);
			it->first->setSize(0, 0);
			if (it->first->getSize().x() > maxLblWidth)
				maxLblWidth = it->first->getSize().x(); // +6;
		}

		float rowHeight = (font->getLetterHeight() + 2) / mMD_Grid->getSize().y();

		for (unsigned int i = 0; i < mMD_Pairs.size(); i++)
			mMD_Grid->setRowHeightPerc(i * 2, rowHeight);

		mMD_ReleaseDate->setFont(font);
		mMD_Developer->setFont(font);
		mMD_Publisher->setFont(font);
		mMD_Genre->setFont(font);
		mMD_Players->setFont(font);

		mMD_Grid->setColWidthPerc(0, (maxLblWidth * 1.2f) / mMD_Grid->getSize().x());

		// rating is manually sized
		mMD_Rating->setSize(mMD_Grid->getColWidth(2), font->getHeight() * 0.65f);
		mMD_Grid->onSizeChanged();

		mResultDesc->setFont(font);
	}
}

void ScraperSearchComponent::updateViewStyle()
{
	// unlink description and result list and result name
	mGrid.removeEntry(mResultName);
	mGrid.removeEntry(mResultDesc);
	mGrid.removeEntry(mResultList);

	// fake row where name would be
	mGrid.setEntry(std::make_shared<GuiComponent>(mWindow), Vector2i(2, 0), false, true, Vector2i(3, 1), GridFlags::BORDER_TOP);

	// show result list on the right
	mGrid.setEntry(mResultList, Vector2i(0, 0), true, true, Vector2i(1, 5), GridFlags::BORDER_RIGHT | GridFlags::BORDER_TOP | GridFlags::BORDER_BOTTOM);

	// show description under image/info
	mGrid.setEntry(mResultDesc, Vector2i(2, 3), false, true, Vector2i(2, 1));

	// fake row where name would be
	mGrid.setEntry(std::make_shared<GuiComponent>(mWindow), Vector2i(1, 4), false, true, Vector2i(4, 1), GridFlags::BORDER_BOTTOM);
}

bool ScraperSearchComponent::input(InputConfig* config, Input input)
{
	const bool isBackDown = config->isMappedTo(BUTTON_BACK, input) && input.value != 0;
	if (es_scraper_search_input(mState, isBackDown, false) == EsScraperSearchInputAction::StopAndDone)
	{
		stop();
		onSearchDone();
		return true;
	}

	const bool isOkDown = config->isMappedTo(BUTTON_OK, input) && input.value != 0;
	if (es_scraper_search_input(mState, isBackDown, isOkDown) == EsScraperSearchInputAction::Consume)
		return true;

	return GuiComponent::input(config, input);
}

void ScraperSearchComponent::render(const Transform4x4f& parentTrans)
{
	Transform4x4f trans = parentTrans * getTransform();

	renderChildren(trans);

	if (es_scraper_search_is_blocked(mState))
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0x00000011, 0x00000011);

		mBusyAnim.render(trans);
	}
}

std::vector<HelpPrompt> ScraperSearchComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mGrid.getHelpPrompts();
	if (getSelectedIndex() != -1)
		prompts.push_back(HelpPrompt(BUTTON_OK, _("ACCEPT RESULT")));

	return prompts;
}

void ScraperSearchComponent::onFocusGained()
{
	mGrid.onFocusGained();
}

void ScraperSearchComponent::onFocusLost()
{
	mGrid.onFocusLost();
}
