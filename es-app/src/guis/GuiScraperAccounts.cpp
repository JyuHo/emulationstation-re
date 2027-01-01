#include "guis/GuiScraperAccounts.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "es_rust.h"
#include "es_rust_ui_texts.h"
#include "guis/SettingsRow.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdint>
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
	std::vector<uint8_t> configured;
	configured.reserve(all.size());
	for (const Site& site : all)
		configured.push_back(Settings::getInstance()->getString(site.fields.front().setting).empty() ? 0 : 1);
	std::string text;
	es_scraper_accounts_state(configured.data(), configured.size(), &UiTexts::host(), &text, Utils::RustText::append);
	return text;
}
