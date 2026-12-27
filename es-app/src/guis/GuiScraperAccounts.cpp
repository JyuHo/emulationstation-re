#include "guis/GuiScraperAccounts.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "es_rust.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <vector>

namespace
{
	struct Field
	{
		std::string name;
		std::string setting;
		bool isSecret;
	};

	// The site does not work without the first field
	struct Site
	{
		std::string name;
		std::vector<Field> fields;

		std::string state() const
		{
			const std::string value = Settings::getInstance()->getString(fields.front().setting);
			if (value.empty())
				return _("NOT CONFIGURED");
			return fields.front().isSecret ? "*********" : value;
		}
	};

	std::vector<Site> sites()
	{
		std::vector<Site> result;
		es_scraper_accounts(&result, [](void* context, const EsAccountField* field)
		    {
			auto& sites = *static_cast<std::vector<Site>*>(context);
			const std::string site = Utils::RustText::text(field->site);
			if (sites.empty() || sites.back().name != site)
				sites.push_back({ site, {} });
			sites.back().fields.push_back({ settingsRowText(field->label), Utils::RustText::text(field->setting), field->isSecret }); });
		return result;
	}

	void openSite(Window* window, const Site& site)
	{
		auto* page = new GuiSettings(window, site.name);
		for (const Field& field : site.fields)
			page->addInputTextConfigRow(field.name, field.setting, field.isSecret, true);
		page->onFinalize([]
		    { Settings::getInstance()->saveFile(); });
		window->pushGui(page);
	}
}   // namespace

GuiScraperAccounts::GuiScraperAccounts(Window* window)
    : GuiServiceList(window, _("SCRAPER ACCOUNTS"))
{
	for (const Site& site : sites())
		addService({ site.name, "", [site]
		    { return site.state(); }, [window, site]
		    { openSite(window, site); } });
}

std::string GuiScraperAccounts::state()
{
	const std::vector<Site> all = sites();
	const auto count = static_cast<int>(std::ranges::count_if(all, [](const Site& site)
	    { return !Settings::getInstance()->getString(site.fields.front().setting).empty(); }));
	if (count == 0)
		return _("NOT CONFIGURED");
	return Utils::String::format(ngettext("%i ACCOUNT OF %i", "%i ACCOUNTS OF %i", count), count, static_cast<int>(all.size()));
}
