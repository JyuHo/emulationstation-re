#include "guis/GuiRommSettings.h"

#include "components/SwitchComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"

using namespace Romm;

void GuiRommSettings::openMediaSelection(bool fromLibrary)
{
	Window* window = mWindow;
	RommConfig config = RommConfig::load();

	auto gui = new GuiSettings(window, fromLibrary ? _("SYNC FROM LIBRARY").c_str() : _("DOWNLOAD ALONG WITH ROM").c_str());
	auto switches = std::make_shared<std::vector<std::pair<Media, std::shared_ptr<SwitchComponent>>>>();

	for (const auto& m : allMedia())
	{
		if (m.imageOnly)
			continue;   // only in IMAGE SHOWN

		auto sw = std::make_shared<SwitchComponent>(window);
		sw->setState(fromLibrary ? config.syncs(m.type) : config.withRom(m.type));
		gui->addWithLabel(_(m.label), sw);
		switches->push_back(std::make_pair(m.type, sw));
	}

	gui->addSaveFunc([fromLibrary, switches]
	    {
		bool changed = false;

		for (const auto& item : *switches)
		{
			const MediaInfo& m = mediaInfo(item.first);
			bool on = item.second->getState();
			bool was = fromLibrary ? RommConfig::load().syncs(item.first) : RommConfig::load().withRom(item.first);
			if (on != was)
				changed = true;

			// Written even when off, so the legacy keys and the default cover no longer apply
			SystemConf::getInstance()->set(std::string(fromLibrary ? CONF_SYNC_PREFIX : CONF_WITHROM_PREFIX) + m.key, on ? "1" : "0");
		}

		SystemConf::getInstance()->saveSystemConf();

		// Fetch the newly selected media right away
		if (fromLibrary && changed && RommConfig::load().isUsable())
			RommSync::requestSync(false); });

	window->pushGui(gui);
}
