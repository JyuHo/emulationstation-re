#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// Frontend developer tools and maintenance actions.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addDeveloperTools(GuiSettings* s)
{
	s->addGroup(_("TOOLS"));

	// GAME AT STARTUP
	if (!SystemConf::getInstance()->get("global.bootgame.path").empty())
	{
		std::string gamelabel;
		es_boot_game_label(Utils::RustText::view(SystemConf::getInstance()->get("global.bootgame.path")), &gamelabel, Utils::RustText::append);

		s->addWithDescription(_("STOP LAUNCHING THIS GAME AT STARTUP"), gamelabel, nullptr, [s]
		    {
			SystemConf::getInstance()->set("global.bootgame.path", "");
			SystemConf::getInstance()->set("global.bootgame.cmd", "");

			s->close(); });
	}

	// WEB ACCESS
	auto hostName = Utils::String::toLower(ApiSystem::getInstance()->getHostsName());

	auto webAccess = std::make_shared<SwitchComponent>(mWindow);
	webAccess->setState(Settings::getInstance()->getBool("PublicWebAccess"));
	s->addWithDescription(_("ENABLE PUBLIC WEB API ACCESS"), Utils::String::format(_("Allow public web access API using %s").c_str(), std::string("http://" + hostName + ":1234").c_str()), webAccess);
	s->addSaveFunc([webAccess, s]
	    {
	  if (Settings::getInstance()->setBool("PublicWebAccess", webAccess->getState()))
	  {
		  s->setVariable("reboot", true);
		  s->setVariable("exitreboot", true);
	  } });

	// Password of the file manager of the web API, required from the network
	s->addInputTextRow(_("WEB ACCESS PASSWORD"), Settings::getInstance()->getString("WebAccessPassword"), true, nullptr, [](const std::string& value)
	    { Settings::getInstance()->setString("WebAccessPassword", value); });

	// log level
	auto logLevel = std::make_shared<OptionListComponent<std::string>>(mWindow, _("LOG LEVEL"), false);
	es_log_level_choices(Utils::RustText::view(Settings::getInstance()->getString("LogLevel")), logLevel.get(), [](void* out, EsRowLabel label, EsText value, bool isChosen)
	    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(label), Utils::RustText::text(value), isChosen); });

	s->addWithLabel(_("LOG LEVEL"), logLevel);
	s->addSaveFunc([logLevel]
	    {
		if (Settings::getInstance()->setString("LogLevel", Utils::RustText::text(es_log_level_setting(Utils::RustText::view(logLevel->getSelected())))))
		{
			Log::init();
		} });

	s->addWithDescription(_("CLEAN GAMELISTS & REMOVE UNUSED MEDIA"), _("Remove unused entries, and clean references to missing medias."), nullptr, [this]
	    { mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE?"), _("YES"), [&]
		      {
			int idx = 0;
			for (auto system : SystemData::sSystemVector)
			{
				mWindow->renderSplashScreen(_("Cleaning") + ": " + system->getFullName(), (float)idx / (float)SystemData::sSystemVector.size());
				cleanupGamelist(system);
				idx++;
			}

			mWindow->closeSplashScreen(); }, _("NO"), nullptr)); });

	s->addWithDescription(_("RESET GAMELISTS USAGE DATA"), _("Reset values of GameTime, PlayCount and LastPlayed metadata."), nullptr, [this]
	    { mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE?"), _("YES"), [&]
		      {
					int idx = 0;
					for (auto system : SystemData::sSystemVector)
					{
						mWindow->renderSplashScreen(_("Cleaning") + ": " + system->getFullName(), (float)idx / (float)SystemData::sSystemVector.size());
						resetGamelistUsageData(system);
						idx++;
					}

					mWindow->closeSplashScreen();

					ViewController::reloadAllGames(mWindow, false); }, _("NO"), nullptr)); });

	s->addWithDescription(_("RESET FILE EXTENSIONS"), _("Reset customized file extensions filters to default."), nullptr, [this]
	    // s->addEntry(_("RESET FILE EXTENSIONS"), false, [this, s]
	    {
		for (auto system : SystemData::sSystemVector)
			Settings::getInstance()->setString(system->getName() + ".HiddenExt", "");

		Settings::getInstance()->saveFile();
		ViewController::reloadAllGames(mWindow, false); });

	s->addEntry(_("REDETECT ALL GAMES' LANG/REGION"), false, [this]
	    {
		Window* window = mWindow;
		window->pushGui(new GuiLoading<int>(window, _("PLEASE WAIT"), [](auto gui)
		{
			for (auto system : SystemData::sSystemVector)
			{
				if (system->isCollection() || !system->isGameSystem())
					continue;

				for (auto game : system->getRootFolder()->getFilesRecursive(GAME))
					game->detectLanguageAndRegion(true);
			}

			return 0;
		})); });

	s->addEntry(_("FIND ALL GAMES WITH NETPLAY/ACHIEVEMENTS"), false, [this]
	    { ThreadedHasher::start(mWindow, ThreadedHasher::HASH_ALL, true); });

	s->addEntry(_("CLEAR CACHES"), true, [this]
	    {
			Utils::FileSystem::deleteDirectoryFiles(Utils::FileSystem::getTempPath());
			Utils::FileSystem::deleteDirectoryFiles(Paths::getCachePath() + "/videothumbs");
			Utils::FileSystem::deleteDirectoryFiles(Utils::FileSystem::getPdfTempPath());

			ViewController::reloadAllGames(mWindow, false); });
}
