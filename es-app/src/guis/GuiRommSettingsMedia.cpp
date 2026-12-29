#include "guis/GuiRommSettings.h"
#include "guis/GuiRommSettingsSwitches.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"
#include "es_rust.h"
#include "es_rust_romm_pages.h"
#include "guis/SettingsRowRomm.h"
#include "romm/RommMediaCache.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

using namespace Romm;

namespace
{
	// The medias of the library, or the ones that come with a downloaded game
	void openMediaSwitches(Window* window, bool isLibrary)
	{
		const RommConfig config = RommConfig::load();
		const std::string prefix = isLibrary ? CONF_SYNC_PREFIX : CONF_WITHROM_PREFIX;

		std::vector<RommSwitches::Item> items;
		RommSwitches::States before;
		for (const auto& media : allMedia())
		{
			if (media.imageOnly)
				continue;
			const bool isOn = isLibrary ? config.syncs(media.type) : config.withRom(media.type);
			items.push_back({ prefix + media.key, _(media.label.c_str()), "", isOn });
			before.emplace_back(prefix + media.key, isOn);
		}

		RommSwitches::open(window, isLibrary ? _("SYNC FROM LIBRARY") : _("DOWNLOAD ALONG WITH ROM"), items, [isLibrary, before](const RommSwitches::States& states)
		    {
			// Written even when off, so the legacy keys and the default cover no longer apply
			for (const auto& [setting, isOn] : states)
				SystemConf::getInstance()->set(setting, isOn ? "1" : "0");
			if (es_romm_media_should_follow(isLibrary, states != before))
				followRommChange(EsRowAfter::RommMedias); });
	}

	std::string cacheText()
	{
		const RommConfig config = RommConfig::load();
		const unsigned long long used = mediaCacheUsage(config.baseUrl());
		std::string text = _("USED") + ": ";
		es_romm_cache_use(used, mediaCacheLimit(config, used), &text, Utils::RustText::append);
		return text;
	}
}   // namespace

void GuiRommSettings::openMedia()
{
	Window* window = mWindow;
	auto page = new GuiSettings(window, _("MEDIA"));

	SettingsPartLinks links;
	links.open = [window](EsRowAction action)
	{ openMediaSwitches(window, action == EsRowAction::RommLibraryMedias); };
	links.about[CONF_CACHE_SIZE] = cacheText();
	page->addPart(EsSettingsPart::RommMedia, links);

	page->addSaveFunc([window, page]
	    {
		if (page->getVariable("reloadGames"))
			window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });
	window->pushGui(page);
}
