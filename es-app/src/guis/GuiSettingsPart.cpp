// The parts of the pages that rust/es-utils/src/settings_page.rs describes.
#include "guis/GuiSettings.h"

#include "guis/SettingsRow.h"

// "marks": EsRowMarks, that the page reads when it closes
void GuiSettings::onValueChanged(EsRowAfter after, uint8_t marks)
{
	followSettingsChange(after);

	if (marks & ES_ROW_RELOAD_ALL)
		setVariable("reloadAll", true);
	if (marks & ES_ROW_RELOAD_COLLECTIONS)
		setVariable("reloadCollections", true);
	if (marks & ES_ROW_RELOAD_GAMES)
		setVariable("reloadGames", true);
	if (marks & ES_ROW_REBOOT)
		setVariable("reboot", true);
}

void GuiSettings::addPart(EsSettingsPart part, const SettingsPartLinks& links)
{
	struct Page
	{
		GuiSettings* settings;
		const SettingsPartLinks& links;
	} page = { this, links };

	es_settings_rows(part, &page, hasSettingsNeed, [](void* context, const EsSettingsRow* row)
	    {
		const Page* page = static_cast<Page*>(context);
		page->settings->addPartRow(*row, page->links); });
}
