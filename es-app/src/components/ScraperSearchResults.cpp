// Results of a scraper search: the component builds one group per engine, with an icon per media
// the result carries, and keeps the information pane in sync with the selected row. An empty
// result shows the skip row, or the configuration warning when the configured scraper disappeared.
#include "components/ScraperSearchComponent.h"

#include "components/ComponentList.h"
#include "components/DateTimeEditComponent.h"
#include "components/ImageComponent.h"
#include "components/RatingComponent.h"
#include "components/TextComponent.h"
#include "components/WebImageComponent.h"
#include "es_rust_scraper_search.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"
#include "Log.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "Window.h"

#include <string>
#include <vector>

namespace
{
	std::string translated(EsRowLabel label)
	{
		const std::string text = Utils::RustText::text(label.text);
		return label.isTranslated ? std::string(_(text.c_str())) : text;
	}

	void appendLabel(std::string& text, EsRowLabel piece)
	{
		text += translated(piece);
	}

	struct InfoValues
	{
		bool hasResult = false;
		bool ratingVisible = false;
		std::string name;
		std::string desc;
		std::string thumbnail;
		std::string rating;
		std::string releaseDate;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
	};
}   // namespace

void ScraperSearchComponent::onSearchDone(bool isReallyFinished)
{
	mResultList->clear();
	mResultList->setReadOnly(!isReallyFinished);

	const auto& theme = ThemeData::getMenuTheme();
	auto font = theme->Text.font;
	unsigned int color = theme->Text.color;

	const std::vector<std::string> registry = Scraper::getScraperList();
	const std::vector<EsText> registryViews = Utils::RustText::views(registry);

	struct DoneContext
	{
		ScraperSearchComponent* component;
		std::shared_ptr<Font> font;
		unsigned int color;
	};
	DoneContext context = { this, font, color };
	const bool resetCursor = es_scraper_search_plan_done(mState, isReallyFinished, Scraper::isValidConfiguredScraper(),
	    { registryViews.data(), registryViews.size() }, &context, [](void* context, const EsScraperSearchDoneItem* item)
	    {
		DoneContext* done = static_cast<DoneContext*>(context);
		ScraperSearchComponent* self = done->component;
		const std::string text = Utils::RustText::text(item->text.text);
		switch (item->kind)
		{
		case EsScraperSearchDoneKind::InvalidConfigured:
			self->mWindow->pushGui(new GuiMsgBox(self->mWindow, text, "FINISH", self->mSkipCallback));
			break;
		case EsScraperSearchDoneKind::SkipRow:
		{
			ComponentListRow row;
			row.addElement(std::make_shared<TextComponent>(self->mWindow, translated(item->text), done->font, done->color), true);
			if (self->mSkipCallback)
				row.makeAcceptInputHandler(self->mSkipCallback);
			self->mResultList->addRow(row);
			break;
		}
		case EsScraperSearchDoneKind::Group:
			self->mResultList->addGroup(text);
			break;
		case EsScraperSearchDoneKind::Row:
		{
			ComponentListRow row;
			row.elements.clear();
			row.addElement(std::make_shared<TextComponent>(self->mWindow, text, done->font, done->color), true);
			ScraperSearchResult result = self->mScrapEngines[item->engine]->results[item->result];
			row.makeAcceptInputHandler([self, result] { self->returnResult(result); });
			self->mResultList->addRow(row, false, true, Utils::RustText::text(item->userData));
			break;
		}
		} });

	if (resetCursor)
		mGrid.resetCursor();

	if (isReallyFinished)
	{
		es_scraper_search_finish_done(mState);
		updateInfoPane();

		if (mSearchDoneCallback)
			mSearchDoneCallback();
	}
}

void ScraperSearchComponent::onSearchError(const std::string& error)
{
	LOG(LogInfo) << "ScraperSearchComponent search error: " << error;

	std::string message;
	es_scraper_search_error_text(Utils::RustText::view(error), &message, [](void* context, EsRowLabel piece)
	    { appendLabel(*static_cast<std::string*>(context), piece); });

	mWindow->pushGui(new GuiMsgBox(mWindow, message,
	    _("RETRY"), std::bind(&ScraperSearchComponent::search, this, mInitialSearch),
	    _("SKIP"), mSkipCallback,
	    _("CANCEL"), mCancelCallback, ICON_ERROR));
}

int ScraperSearchComponent::getSelectedIndex()
{
	const bool isListSelected = mGrid.getSelectedComponent() == mResultList;
	const std::string userData = mResultList->getSelectedUserData();
	return es_scraper_search_selected_index(mState, isListSelected, Utils::RustText::view(userData));
}

void ScraperSearchComponent::updateInfoPane()
{
	InfoValues values;
	const bool updated = es_scraper_search_update_info_pane(mState, mResultList->getCursorIndex(),
	    mGrid.getSelectedComponent() == mResultList, Utils::RustText::view(mResultList->getSelectedUserData()),
	    &values, [](void* context, const EsScraperSearchInfoPane* pane)
	    {
		InfoValues& values = *static_cast<InfoValues*>(context);
		values.hasResult = pane->hasResult;
		values.ratingVisible = pane->ratingVisible;
		values.name = Utils::RustText::text(pane->name);
		values.desc = Utils::RustText::text(pane->desc);
		values.thumbnail = Utils::RustText::text(pane->thumbnail);
		values.rating = Utils::RustText::text(pane->rating);
		values.releaseDate = Utils::RustText::text(pane->releaseDate);
		values.developer = Utils::RustText::text(pane->developer);
		values.publisher = Utils::RustText::text(pane->publisher);
		values.genre = Utils::RustText::text(pane->genre);
		values.players = Utils::RustText::text(pane->players); });
	if (!updated)
		return;

	if (values.hasResult)
	{
		mResultName->setText(values.name);
		mResultDesc->setText(values.desc);

		mResultThumbnail->setImage("");
		mResultThumbnail->setImage(values.thumbnail);

		// metadata
		mMD_Rating->setVisible(values.ratingVisible);
		mMD_Rating->setValue(values.rating);

		mMD_ReleaseDate->setValue(values.releaseDate);
		mMD_Developer->setText(values.developer);
		mMD_Publisher->setText(values.publisher);
		mMD_Genre->setText(values.genre);
		mMD_Players->setText(values.players);

		for (const auto& pair : mMD_Pairs)
		{
			pair.first->setVisible(true);
			pair.second->setVisible(true);
		}

		mGrid.onSizeChanged();
	}
	else
	{
		mResultName->setText("");
		mResultDesc->setText("");
		mResultThumbnail->setImage("");

		// metadata
		mMD_Rating->setValue("");
		mMD_ReleaseDate->setValue("");
		mMD_Developer->setText("");
		mMD_Publisher->setText("");
		mMD_Genre->setText("");
		mMD_Players->setText("");
	}
}
