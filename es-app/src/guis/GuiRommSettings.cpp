#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiLoading.h"
#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommPairing.h"
#include "guis/GuiRommBios.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"

#include "romm/RommAuth.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommCollections.h"
#include "romm/RommMedia.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"

#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

using namespace Romm;

static std::string accountText(const RommConfig& config)
{
	if (!config.isPaired())
		return _("NOT PAIRED");

	return config.username.empty() ? _("PAIRED") : _("PAIRED AS") + " " + config.username;
}

GuiRommSettings::GuiRommSettings(Window* window) : GuiSettings(window, _("ROMM").c_str())
{
	RommConfig config = RommConfig::load();
	mWasEnabled = config.enabled;
	mNeedsMenuReload = false;

	auto theme = ThemeData::getMenuTheme();

	addGroup(_("INTEGRATION"));

	mEnabled = addSwitch(_("ENABLE ROMM INTEGRATION"),
		_("Show RomM in the main menu and use the server as a game source."),
		CONF_ENABLED, false, [this] { mNeedsMenuReload = true; });

	addGroup(_("SERVER"));

	addInputTextRow(_("SERVER ADDRESS"), config.url, false, nullptr, [this](const std::string& value)
	{
		bool wasPaired = RommConfig::load().isPaired();

		SystemConf::getInstance()->set(CONF_URL, normalizeUrl(value));
		SystemConf::getInstance()->saveSystemConf();

		// A token belongs to the server that issued it: changing the address unpairs.
		RommConfig after = RommConfig::load();
		if (!after.token.empty() && !after.isPaired())
		{
			RommConfig::clearCredentials(true);
			if (wasPaired)
				mWindow->displayNotificationMessage(_("ROMM SERVER CHANGED; THIS DEVICE IS NOW UNPAIRED"));
		}

		if (mStatus != nullptr)
		{
			mStatus->setText(accountText(RommConfig::load()));
			mMenu.updateSize();
		}
	});

	mInsecure = addSwitch(_("ALLOW SELF-SIGNED CERTIFICATE"),
		_("Only for HTTPS servers using a certificate you created yourself."),
		CONF_INSECURE, false, nullptr);

	addGroup(_("ACCOUNT"));

	mStatus = std::make_shared<TextComponent>(window, accountText(config), theme->Text.font, theme->Text.color);
	addWithLabel(_("STATUS"), mStatus);

	addEntry(_("TEST CONNECTION"), true, [this] { testConnection(); });
	addEntry(_("PAIR THIS DEVICE"), true, [this] { pairDevice(); });
	addEntry(_("ENTER A PAIRING CODE"), true, [this] { enterPairingCode(); });

	if (config.isPaired())
		addEntry(_("UNPAIR THIS DEVICE"), true, [this] { unpair(); });

	addGroup(_("LIBRARY"));

	std::string syncStatus = RommSync::getStatus();
	addWithLabel(_("SYNC STATUS"), std::make_shared<TextComponent>(window, syncStatus.empty() ? _("NOT SYNCHRONIZED") : syncStatus, theme->Text.font, theme->Text.color));

	addEntry(_("SYNCHRONIZE NOW"), true, [this]
	    {
		if (RommSync::requestSync(true))
			mWindow->displayNotificationMessage(_("ROMM SYNCHRONIZATION STARTED"));
		else
			mWindow->displayNotificationMessage(_("ROMM SYNCHRONIZATION ALREADY RUNNING")); });

	addEntry(_("APPLY LIBRARY CHANGES"), true, [this]
	    {
		Window* window = mWindow;
		close(); // saves the switches

		RommSync::clearPendingChanges();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	addEntry(_("SYSTEMS"), true, [this]
	    { openSystems(); });
	addEntry(_("COLLECTIONS"), true, [this]
	    { openCollections(); });
	addEntry(_("BIOS"), true, [this]
	    { openBios(); });

	addGroup(_("SETTINGS"));

	addEntry(_("MEDIA"), true, [this]
	    { openMedia(); });

	addSwitch(_("SYNC FAVORITES"), _("Games in your RomM favorites are EmulationStation favorites."),
	    CONF_FAVORITES, false, [this]
	    {
			Window* window = mWindow;
			window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	std::string playDescription = _("Send the play time of RomM games to RomM.");
	if (!config.scopes.empty() && !config.hasScope("roms.user.write"))
		playDescription = _("Pair this device again to allow it.");
	else if (RommPlaySessions::missingPermission())
		playDescription = _("Refused by RomM: pair this device again.");

	addSwitch(_("SYNC PLAY TIME"), playDescription, CONF_PLAYSESSIONS, false, []
	    {
		if (SystemConf::getInstance()->getBool(CONF_PLAYSESSIONS, false))
			RommPlaySessions::flushAsync(); });

	std::string saveDescription = _("Save files and save states follow you between devices.");
	if (!config.scopes.empty() && (!config.hasScope("assets.write") || !config.hasScope("devices.read") || !config.hasScope("devices.write")))
		saveDescription = _("Pair this device again to allow it.");

	addSwitch(_("SYNC SAVES"), saveDescription, CONF_SYNCSAVES, false, []
	    {
		if (SystemConf::getInstance()->getBool(CONF_SYNCSAVES, false))
			RommSaves::syncAllAsync(); });

	std::string saveStatus = RommSaves::getStatus();
	addWithLabel(_("SAVE SYNC STATUS"), std::make_shared<TextComponent>(window, saveStatus.empty() ? _("NOT SYNCHRONIZED") : saveStatus, theme->Text.font, theme->Text.color));

	addEntry(_("SYNC SAVES NOW"), true, [this]
	    {
		if (!SystemConf::getInstance()->getBool(CONF_SYNCSAVES, false))
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ENABLE THE SAVE SYNC FIRST.")));
		else
		{
			RommSaves::syncAllAsync();
			mWindow->displayNotificationMessage(_("SAVE SYNCHRONIZATION STARTED"));
		} });

	onFinalize([this]
	{
		bool reload = mNeedsMenuReload || SystemConf::getInstance()->getBool(CONF_ENABLED, false) != mWasEnabled;
		if (!reload)
			return;

		Window* window = mWindow;
		window->postToUiThread([window]
		{
			// Rebuild the menu behind the settings screen so the RomM entry appears or disappears.
			GuiComponent* top = window->peekGui();
			if (dynamic_cast<GuiMenu*>(top) != nullptr)
			{
				delete top;
				window->pushGui(new GuiMenu(window, false));
			}
		});
	});
}

void GuiRommSettings::open(Window* window)
{
	window->pushGui(new GuiRommSettings(window));
}

RommConfig GuiRommSettings::currentConfig()
{
	RommConfig config = RommConfig::load();

	// Values being edited are not saved before the screen closes.
	config.url = SystemConf::getInstance()->get(CONF_URL);
	if (mEnabled != nullptr)
		config.enabled = mEnabled->getState();
	if (mInsecure != nullptr)
		config.allowSelfSigned = mInsecure->getState();

	return config;
}

void GuiRommSettings::reopen()
{
	Window* window = mWindow;
	close();
	window->pushGui(new GuiRommSettings(window));
}

void GuiRommSettings::testConnection()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."),
		[config](IGuiLoadingHandler*)
		{
			return probeServer(config.baseUrl(), config.allowSelfSigned);
		},
		[window](ServerInfo info)
		{
			if (!info.reachable)
			{
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			}

			std::string message = _("ROMM SERVER REACHABLE") + "\n" +
				_("VERSION") + ": " + (info.version.empty() ? _("UNKNOWN") : info.version);

			message += "\n";
			message += info.supportsDevicePairing
				? _("DEVICE PAIRING IS AVAILABLE")
				: _("USE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE");

			window->pushGui(new GuiMsgBox(window, message));
		}));
}

void GuiRommSettings::pairDevice()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	std::string url = config.baseUrl();
	bool insecure = config.allowSelfSigned;

	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."),
		[url, insecure](IGuiLoadingHandler*)
		{
			return probeServer(url, insecure);
		},
		[this, window, config](ServerInfo info)
		{
			if (!info.reachable)
			{
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			}

			if (!info.supportsDevicePairing)
			{
				enterPairingCode();
				return;
			}

			window->pushGui(new GuiRommPairing(window, config, [this](bool paired)
			{
				if (paired)
			    {
				    RommSync::requestSync(true);
				    reopen();
			    }
			}));
		}));
}

void GuiRommSettings::enterPairingCode()
{
	RommConfig config = currentConfig();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	Window* window = mWindow;
	auto onCode = [this, window, config](const std::string& code)
	{
		window->pushGui(new GuiLoading<std::string>(window, _("PAIRING..."),
			[config, code](IGuiLoadingHandler*)
			{
				RommConfig cfg = config;
				std::string error;
				return exchangePairingCode(cfg, code, error) ? std::string() : error;
			},
			[this, window](std::string error)
			{
				if (!error.empty())
				{
					window->pushGui(new GuiMsgBox(window, _("PAIRING FAILED") + "\n" + error,
						_("OK"), nullptr, ICON_ERROR));
					return;
				}

				window->displayNotificationMessage(_("PAIRED WITH ROMM"));
			    RommSync::requestSync(true);
			    reopen();
			}));
	};

	if (Settings::getInstance()->getBool("UseOSK"))
		window->pushGui(new GuiTextEditPopupKeyboard(window, _("ROMM PAIRING CODE"), "", onCode, false));
	else
		window->pushGui(new GuiTextEditPopup(window, _("ROMM PAIRING CODE"), "", onCode, false));
}

void GuiRommSettings::unpair()
{
	Window* window = mWindow;

	window->pushGui(new GuiMsgBox(window, _("UNPAIR THIS DEVICE FROM ROMM?"),
		_("YES"), [this]
		{
			RommConfig::clearCredentials(true);
			reopen();
		},
		_("NO"), nullptr));
}

// Number of games in a system's snapshot file (counted without a full XML parse)
static int countSnapshotGames(const std::string& path)
{
	std::string text = Utils::FileSystem::readAllText(path);

	int count = 0;
	for (size_t pos = text.find("<rom "); pos != std::string::npos; pos = text.find("<rom ", pos + 5))
		count++;

	return count;
}

static std::string cacheSizeText(unsigned long long bytes)
{
	char buf[32];
	if (bytes >= 1024ULL * 1024ULL * 1024ULL)
		snprintf(buf, sizeof(buf), "%.1f GB", bytes / (1024.0 * 1024.0 * 1024.0));
	else
		snprintf(buf, sizeof(buf), "%.0f MB", bytes / (1024.0 * 1024.0));

	return buf;
}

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
	for (auto& m : allMedia())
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

void GuiRommSettings::openMediaSelection(bool fromLibrary)
{
	Window* window = mWindow;
	RommConfig config = RommConfig::load();

	auto gui = new GuiSettings(window, fromLibrary ? _("SYNC FROM LIBRARY").c_str() : _("DOWNLOAD ALONG WITH ROM").c_str());
	auto switches = std::make_shared<std::vector<std::pair<Media, std::shared_ptr<SwitchComponent>>>>();

	for (auto& m : allMedia())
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

		for (auto& item : *switches)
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

void GuiRommSettings::openSystems()
{
	RommConfig config = RommConfig::load();
	std::string libraryDir = getLibraryDir(config.baseUrl());

	// Systems with RomM games, sorted by full name
	std::vector<std::pair<std::string, std::string>> systems;   // full name, system
	if (Utils::FileSystem::isDirectory(libraryDir))
	{
		for (auto file : Utils::FileSystem::getDirContent(libraryDir, false, false))
		{
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".xml")
				continue;

			std::string system = Utils::FileSystem::getStem(file);
			systems.push_back(std::make_pair(RommCatalog::getSystemFullName(system), system));
		}
	}

	if (systems.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM GAMES YET. SYNCHRONIZE FIRST.")));
		return;
	}

	std::sort(systems.begin(), systems.end(), [](const std::pair<std::string, std::string>& a, const std::pair<std::string, std::string>& b)
	    { return Utils::String::toLower(a.first) < Utils::String::toLower(b.first); });

	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("ROMM SYSTEMS").c_str());
	auto switches = std::make_shared<std::vector<std::pair<std::string, std::shared_ptr<SwitchComponent>>>>();

	for (auto& item : systems)
	{
		int games = countSnapshotGames(libraryDir + "/" + item.second + ".xml");

		auto sw = std::make_shared<SwitchComponent>(window);
		sw->setState(config.hiddenSystems.find(item.second) == config.hiddenSystems.cend());
		gui->addWithDescription(item.first, std::to_string(games) + " " + _("GAMES"), sw);
		switches->push_back(std::make_pair(item.second, sw));
	}

	std::set<std::string> before = config.hiddenSystems;

	gui->addSaveFunc([window, switches, before]
	    {
		// Keep hidden systems that are not in the list (no RomM games right now)
		std::set<std::string> hidden = before;
		for (auto& item : *switches)
		{
			if (item.second->getState())
				hidden.erase(item.first);
			else
				hidden.insert(item.first);
		}

		if (hidden == before)
			return;

		saveHiddenSystems(hidden);
		SystemConf::getInstance()->saveSystemConf();
		RommSync::clearPendingChanges();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	window->pushGui(gui);
}

void GuiRommSettings::openCollections()
{
	RommConfig config = RommConfig::load();

	std::vector<RommCollection> collections;
	readCollectionsSnapshot(getCollectionsSnapshotPath(config.baseUrl()), collections);

	if (collections.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("NO ROMM COLLECTIONS YET. SYNCHRONIZE FIRST.")));
		return;
	}

	std::sort(collections.begin(), collections.end(), [](const RommCollection& a, const RommCollection& b)
	    { return Utils::String::toLower(collectionDisplayName(a)) < Utils::String::toLower(collectionDisplayName(b)); });

	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("ROMM COLLECTIONS").c_str());
	auto switches = std::make_shared<std::vector<std::pair<std::string, std::shared_ptr<SwitchComponent>>>>();

	for (auto& c : collections)
	{
		auto sw = std::make_shared<SwitchComponent>(window);
		sw->setState(config.collections.find(c.key) != config.collections.cend());

		std::string description = std::to_string(c.games.size()) + " " + _("GAMES");
		if (c.smart)
			description += " - " + _("SMART COLLECTION");

		gui->addWithDescription(collectionDisplayName(c), description, sw);
		switches->push_back(std::make_pair(c.key, sw));
	}

	std::set<std::string> before = config.collections;

	gui->addSaveFunc([window, switches, before]
	    {
		// Keep selected collections that are not in the list (not on the server right now)
		std::set<std::string> selected = before;
		for (auto& item : *switches)
		{
			if (item.second->getState())
				selected.insert(item.first);
			else
				selected.erase(item.first);
		}

		if (selected == before)
			return;

		saveSelectedCollections(selected);
		SystemConf::getInstance()->saveSystemConf();
		window->postToUiThread([window] { ViewController::reloadAllGames(window, false); }); });

	window->pushGui(gui);
}

void GuiRommSettings::openBios()
{
	Window* window = mWindow;
	auto gui = new GuiSettings(window, _("BIOS").c_str());

	gui->addWithLabel(_("FIRMWARE AVAILABLE"), std::make_shared<TextComponent>(window, std::to_string(firmwareCount()), ThemeData::getMenuTheme()->Text.font, ThemeData::getMenuTheme()->Text.color));

	gui->addEntry(_("DOWNLOAD ALL ROMM FIRMWARE"), true, [window]
	    { GuiRommBios::downloadAll(window); });
	gui->addEntry(_("DOWNLOAD MISSING BIOS"), true, [window]
	    { GuiRommBios::downloadMissing(window); });

	window->pushGui(gui);
}
