// The parts of the pages that rust/es-utils/src/settings_page.rs describes.
#include "guis/GuiSettings.h"

#include "guis/SettingsRow.h"
#include "utils/RustText.h"

void GuiSettings::addPart(EsSettingsPart part, const SettingsPartLinks& links)
{
	struct Page
	{
		GuiSettings* settings;
		const SettingsPartLinks& links;
	} page = { this, links };

	const auto has = [](void* context, EsSettingsNeed need)
	{
		const auto& hasLink = static_cast<Page*>(context)->links.has;
		return hasSettingsNeed(context, need) || (hasLink != nullptr && hasLink(need));
	};
	es_settings_rows(part, Utils::RustText::view(links.prefix), &page, has, [](void* context, const EsSettingsRow* row)
	    {
		const Page* page = static_cast<Page*>(context);
		page->settings->addPartRow(*row, page->links); });
}
