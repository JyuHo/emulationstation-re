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
	const EsScraperSearchFixedEntries fixed = es_scraper_search_fixed_entries();
	mGrid.setEntry(std::make_shared<GuiComponent>(mWindow), Vector2i(fixed.leftSpacer.x, fixed.leftSpacer.y), fixed.leftSpacer.canFocus,
	    fixed.leftSpacer.resize, Vector2i(fixed.leftSpacer.width, fixed.leftSpacer.height), fixed.leftSpacer.borders);

	mResultName = std::make_shared<TextComponent>(mWindow, "Result name", theme->Text.font, theme->Text.color);

	mResultThumbnail = std::make_shared<WebImageComponent>(mWindow, 86400); // 24 hours
	mResultThumbnail->setAllowFading(false);	
	mResultThumbnail->setIsLinear(true);
	mResultThumbnail->setOnImageLoaded([this]() { mGrid.onSizeChanged(); });

	const bool rtl = EsLocale::isRTL();
	const EsScraperSearchCell thumbnailCell = es_scraper_search_thumbnail_cell(rtl);
	mGrid.setEntry(mResultThumbnail, Vector2i(thumbnailCell.x, thumbnailCell.y), false, false);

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
		const EsScraperSearchPairCells cells = es_scraper_search_metadata_pair_cells(rtl, static_cast<int32_t>(i));
		mMD_Grid->setEntry(it->first, Vector2i(cells.label.x, cells.label.y), false, true);
		mMD_Grid->setEntry(it->second, Vector2i(cells.value.x, cells.value.y), false, it->resize);
		i += 2;
	}

	const EsScraperSearchCell metadataCell = es_scraper_search_metadata_cell(rtl);
	mGrid.setEntry(mMD_Grid, Vector2i(metadataCell.x, metadataCell.y), false, false);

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

	const EsScraperSearchGrid layout = es_scraper_search_grid();
	for (int column = 1; column < 5; ++column)
		mGrid.setColWidthPerc(column, layout.columns[column]);

	for (int row : { 0, 1, 2, 4 })
		mGrid.setRowHeightPerc(row, layout.rows[row]);   // 3 is desc

	// limit thumbnail size using setMaxHeight - we do this instead of letting mGrid call setSize because it maintains the aspect ratio
	// we also pad a little so it doesn't rub up against the metadata labels
	const EsScraperSearchSize thumbnail = es_scraper_search_thumbnail_max_size(mGrid.getColWidth(2), mGrid.getRowHeight(1));
	mResultThumbnail->setMaxSize(thumbnail.width, thumbnail.height);

	// metadata
	resizeMetadata();

	mGrid.onSizeChanged();

	mBusyAnim.setSize(mSize);
}

void ScraperSearchComponent::resizeMetadata()
{
	mMD_Grid->setSize(mGrid.getColWidth(3), mGrid.getRowHeight(1));
	if (es_scraper_search_metadata_needed(mMD_Grid->getSize().y(), mMD_Pairs.size()))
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

		const EsScraperSearchMetadataLayout layout = es_scraper_search_metadata_layout(
		    mMD_Grid->getSize().x(), mMD_Grid->getSize().y(), maxLblWidth, font->getLetterHeight(), font->getHeight());

		for (unsigned int i = 0; i < mMD_Pairs.size(); i++)
			mMD_Grid->setRowHeightPerc(i * 2, layout.rowHeightPerc);

		mMD_ReleaseDate->setFont(font);
		mMD_Developer->setFont(font);
		mMD_Publisher->setFont(font);
		mMD_Genre->setFont(font);
		mMD_Players->setFont(font);

		mMD_Grid->setColWidthPerc(0, layout.labelWidthPerc);

		// rating is manually sized
		mMD_Rating->setSize(mMD_Grid->getColWidth(2), layout.ratingHeight);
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

	const EsScraperSearchFixedEntries fixed = es_scraper_search_fixed_entries();
	auto place = [this](const std::shared_ptr<GuiComponent>& component, const EsScraperSearchGridEntry& entry)
	{
		mGrid.setEntry(component, Vector2i(entry.x, entry.y), entry.canFocus, entry.resize, Vector2i(entry.width, entry.height), entry.borders);
	};

	// fake row where name would be
	place(std::make_shared<GuiComponent>(mWindow), fixed.topSpace);

	// show result list on the right
	place(mResultList, fixed.resultList);

	// show description under image/info
	place(mResultDesc, fixed.resultDesc);

	// fake row where name would be
	place(std::make_shared<GuiComponent>(mWindow), fixed.bottomSpace);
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
