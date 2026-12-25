#include "guis/GuiScraperAccounts.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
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
		return {
			{ "SCREENSCRAPER", { { _("USERNAME"), "ScreenScraperUser", false }, { _("PASSWORD"), "ScreenScraperPass", true }, { _("DEVELOPER ID"), "ScreenScraperDevID", false }, { _("DEVELOPER PASSWORD"), "ScreenScraperDevPassword", true } } },
			{ "HFSDB", { { _("USERNAME"), "HfsDBUser", false }, { _("PASSWORD"), "HfsDBPassword", true } } },
			{ "THEGAMESDB", { { _("API KEY"), "GamesDBAPIKey", true } } },
			{ "IGDB", { { _("CLIENT ID"), "IGDBClientID", false }, { _("CLIENT SECRET"), "IGDBSecret", true } } },
			{ "STEAMGRIDDB", { { _("API KEY"), "SteamGridDBAPIKey", true } } },
		};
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
