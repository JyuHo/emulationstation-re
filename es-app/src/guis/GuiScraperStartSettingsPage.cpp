// Options page of the scraper screen: the media sources and the overwrite switches of the current scraper, and
// the scrapers offered for a manual scrape. Rust describes the rows (rust/es-utils/src/settings_page/scraper.rs).
#include "guis/GuiScraperStart.h"

#include "Settings.h"
#include "components/OptionListComponent.h"
#include "es_rust_choices.h"
#include "es_rust_scraper.h"
#include "guis/SettingsRow.h"
#include "utils/RustTexts.h"

namespace
{
	using Sources = OptionListComponent<std::string>;

	void addSources(const std::shared_ptr<Sources>& sources, EsScraperList list, uint32_t medias, const std::string& chosen)
	{
		struct Page
		{
			Sources* sources;
			const std::string& chosen;
		} page = { sources.get(), chosen };
		es_scraper_choices(list, medias, &page, [](void* context, const EsRowLabel* label, EsText text)
		    {
			const Page* page = static_cast<Page*>(context);
			const std::string value = Utils::RustText::text(text);
			page->sources->add(settingsRowText(*label), value, value == page->chosen); });
	}

	// The media that is already the image is not offered for the box
	void followImage(const std::shared_ptr<Sources>& images, const std::shared_ptr<Sources>& boxes, uint32_t medias)
	{
		images->setSelectedChangedCallback([boxes, medias](const std::string& image)
		    {
			struct Page
			{
				Sources* boxes;
				const std::string& image;
			} page = { boxes.get(), image };
			es_scraper_choices(EsScraperList::Box, medias, &page, [](void* context, const EsRowLabel* label, EsText text)
			    {
				const Page* page = static_cast<Page*>(context);
				const std::string value = Utils::RustText::text(text);
				switch (es_scraper_box_choice(Utils::RustText::view(value), Utils::RustText::view(page->image)))
				{
				case EsScraperBoxChoice::Ignore:
					break;
				case EsScraperBoxChoice::Remove:
					page->boxes->remove(settingsRowText(*label));
					break;
				case EsScraperBoxChoice::Add:
					page->boxes->add(settingsRowText(*label), value, false);
					break;
				} }); });
	}
}   // namespace

std::shared_ptr<OptionListComponent<std::string>> GuiScraperStart::addSourceRow(EsScraperList list, uint32_t medias, const std::string& label, const std::string& setting)
{
	auto sources = std::make_shared<Sources>(mWindow, label, false);
	addSources(sources, list, medias, Settings::getInstance()->getString(setting));
	if (sources->size() == 0)
		return sources;

	if (!sources->hasSelection())
		sources->selectFirstItem();
	addWithLabel(label, sources);
	addSaveFunc([sources, setting]
	    { Settings::getInstance()->setString(setting, sources->getSelected()); });
	return sources;
}

void GuiScraperStart::addIncludedScrapers()
{
	const auto excluded = Utils::String::split(Settings::getInstance()->getString("DisabledManualScrapers"), ';');
	auto scrapers = std::make_shared<Sources>(mWindow, _("INCLUDED SCRAPERS"), true);
	for (const auto& engine : Scraper::getScraperList())
		scrapers->add(engine, engine, std::ranges::find(excluded, engine) == excluded.cend());

	addWithLabel(_("INCLUDED SCRAPERS"), scrapers);
	addSaveFunc([scrapers]
	    {
		const auto kept = scrapers->getSelectedObjects();
		const auto engines = Scraper::getScraperList();
		const auto keptViews = Utils::RustText::views(kept);
		const auto engineViews = Utils::RustText::views(engines);
		std::string exclusion;
		es_choices_left_out({ engineViews.data(), engineViews.size() }, { keptViews.data(), keptViews.size() }, &exclusion, Utils::RustText::append);
		Settings::getInstance()->setString("DisabledManualScrapers", exclusion); });
}

// Only the media the current scraper supports are offered, so switching the database never leaves
// a source selected that the next request cannot fill.
void GuiScraperStart::loadSettingsPage()
{
	auto scraper = Scraper::getScraper();
	if (scraper == nullptr)
		return;

	const uint32_t medias = scraper->getMediaSet();
	std::shared_ptr<Sources> images;
	const auto open = [this, medias, &images](EsRowAction row)
	{
		if (row == EsRowAction::ImageSource)
			images = addSourceRow(EsScraperList::Image, medias, _("IMAGE SOURCE"), "ScrapperImageSrc");
		else if (row == EsRowAction::BoxSource)
			followImage(images, addSourceRow(EsScraperList::Box, medias, _("BOX SOURCE"), "ScrapperThumbSrc"), medias);
		else if (row == EsRowAction::LogoSource)
			addSourceRow(EsScraperList::Logo, medias, _("LOGO SOURCE"), "ScrapperLogoSrc");
		else if (row == EsRowAction::IncludedScrapers)
			addIncludedScrapers();
	};
	const auto has = [medias, name = Scraper::getScraperName(scraper)](const EsSettingsNeed& need)
	{
		return es_scraper_need_available(need.kind == EsSettingsNeedKind::Site, need.kind == EsSettingsNeedKind::Media, need.key, need.feature,
		    Utils::RustText::view(name), medias);
	};
	addPart(EsSettingsPart::Scraper, { .open = open, .has = has });
}
