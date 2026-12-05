#include "guis/GuiRommSettings.h"

#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "views/ViewController.h"
#include "Window.h"

#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommMediaCache.h"
#include "romm/RommSync.h"

#include <cstdio>

using namespace Romm;

namespace
{
	std::string cacheSizeText(unsigned long long bytes)
	{
		char buf[32];
		if (bytes >= 1024ULL * 1024ULL * 1024ULL)
			snprintf(buf, sizeof(buf), "%.1f GB", bytes / (1024.0 * 1024.0 * 1024.0));
		else
			snprintf(buf, sizeof(buf), "%.0f MB", bytes / (1024.0 * 1024.0));

		return buf;
	}
}   // namespace

void GuiRommSettings::openMedia()
{
	Window* window = mWindow;
	RommConfig config = RommConfig::load();

	auto gui = new GuiSettings(window, _("MEDIA").c_str());

	gui->addEntry(_("SYNC FROM LIBRARY"), true, [this]
	    { openMediaSelection(true); });
	gui->addEntry(_("DOWNLOAD ALONG WITH ROM"), true, [this]
	    { openMediaSelection(false); });

	auto imageList = std::make_shared<OptionListComponent<std::string>>(window, _("IMAGE SHOWN"), false);
	imageList->add(_("AUTOMATIC"), IMAGE_AUTOMATIC, config.image == IMAGE_AUTOMATIC);

	bool found = config.image == IMAGE_AUTOMATIC;
	for (const auto& m : allMedia())
	{
		if (!m.canBeImage)
			continue;

		imageList->add(_(m.label), m.key, config.image == m.key);
		found = found || config.image == m.key;
	}

	if (!found)
		imageList->selectFirstItem();

	gui->addWithDescription(_("IMAGE SHOWN"),
	    _("Automatic: the cover, else the large cover, a screenshot, the title screen..."), imageList);

	std::string beforeImage = config.image;
	gui->addSaveFunc([window, imageList, beforeImage]
	    {
		std::string image = imageList->getSelected();
		if (image == beforeImage)
			return;

		SystemConf::getInstance()->set(CONF_IMAGE, image);
		SystemConf::getInstance()->saveSystemConf();

		if (RommConfig::load().isUsable())
			RommSync::requestSync(false);

		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	unsigned long long usage = mediaCacheUsage(config.baseUrl());
	unsigned long long limit = mediaCacheLimit(config, usage);
	std::string used = _("USED") + ": " + cacheSizeText(usage) +
	    (limit == ~0ULL ? std::string() : " / " + cacheSizeText(limit));

	auto sizeList = std::make_shared<OptionListComponent<std::string>>(window, _("MEDIA CACHE SIZE"), false);
	sizeList->add(_("AUTOMATIC"), "auto", config.cacheSize == "auto");
	for (auto gb : { 1, 2, 5, 10, 20, 50 })
		sizeList->add(std::to_string(gb) + " GB", std::to_string(gb * 1024), config.cacheSize == std::to_string(gb * 1024));
	sizeList->add(_("UNLIMITED"), "unlimited", config.cacheSize == "unlimited");

	if (!sizeList->hasSelection())
		sizeList->selectFirstItem();

	gui->addWithDescription(_("MEDIA CACHE SIZE"), used, sizeList);

	std::string beforeSize = config.cacheSize;
	gui->addSaveFunc([sizeList, beforeSize]
	    {
		    std::string size = sizeList->getSelected();
		    if (size == beforeSize)
			    return;

		    SystemConf::getInstance()->set(CONF_CACHE_SIZE, size);
		    SystemConf::getInstance()->saveSystemConf();

		    if (RommConfig::load().isUsable())
			    RommSync::requestSync(false);   // applies the new size
	    });

	window->pushGui(gui);
}
