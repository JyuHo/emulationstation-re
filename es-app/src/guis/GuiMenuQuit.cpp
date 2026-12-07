#include "guis/GuiMenuInternal.h"

// Quit and quick access menu, including the current music shortcuts.
//
// The quick access variant adds screensaver, manual and music controls before the usual exit
// actions. Every action closes the menu before handing over to the platform quit helper, and
// confirmation dialogs are used for anything that can lose metadata. The page itself is built
// from the same GuiSettings used by the rest of the menu. Music shortcuts reload the menu in
// place so the playing track stays in sync with the list, and suspend or fast shutdown are only
// offered when the platform script advertises them.

void GuiMenu::openQuitMenu_static(Window* window, bool quickAccessMenu, bool animate)
{

	auto s = new GuiSettings(window, (quickAccessMenu ? _("QUICK ACCESS") : _("QUIT")).c_str());
	s->setCloseButton("select");

	if (quickAccessMenu)
	{
		s->addGroup(_("QUICK ACCESS"));
		if (AudioManager::getInstance()->isSongPlaying())
		{
			std::string songName = AudioManager::getInstance()->getSongName();
			std::string currentSongPath = AudioManager::getInstance()->getCurrentSongPath();

			if (!songName.empty())
			{
				s->addWithDescription(_("SKIP TO THE NEXT SONG"), _("NOW PLAYING") + ": " + songName, nullptr, [s, window]()
				    {
                                              Window* w = window;
                                              AudioManager::getInstance()->playRandomMusic(false);
                                              delete s;
                                              GuiMenu::openQuitMenu_static(w, true, false); }, "iconSound");

				std::string favoritesFile = FavoriteMusicManager::getFavoriteMusicFilePath();
				auto favorites = FavoriteMusicManager::loadFavoriteSongs(favoritesFile);

				bool inFavorites = false;
				for (const auto& fav : favorites)
				{
					if (fav.first == currentSongPath)
					{
						inFavorites = true;
						break;
					}
				}

				std::string fileNameWithoutExt = Utils::FileSystem::getFileName(currentSongPath);
				size_t lastDot = fileNameWithoutExt.find_last_of('.');
				if (lastDot != std::string::npos)
				{
					fileNameWithoutExt = fileNameWithoutExt.substr(0, lastDot);
				}

				if (inFavorites)
				{
					s->addWithDescription(_("REMOVE CURRENT SONG FROM THE FAVORITES PLAYLIST"), "", nullptr, [s, window, currentSongPath, fileNameWithoutExt]()
					    {
                                              Window* w = window;
                                              if (FavoriteMusicManager::getInstance().removeSongFromFavorites(currentSongPath, fileNameWithoutExt, window))
                                              {
                                                  AudioManager::getInstance()->playRandomMusic(true);
                                                  delete s;
                                                  GuiMenu::openQuitMenu_static(w, true, false);
                                              } }, "iconSound");
				}
				else
				{
					s->addWithDescription(_("SAVE CURRENT SONG TO THE FAVORITES PLAYLIST"), "", nullptr, [s, window, currentSongPath, fileNameWithoutExt]()
					    {
                                              Window* w = window;
                                              if (FavoriteMusicManager::getInstance().saveSongToFavorites(currentSongPath, fileNameWithoutExt, window))
                                              {
                                                  Settings::getInstance()->saveFile();
                                                  AudioManager::getInstance()->playRandomMusic(true);
                                                  delete s;
                                                  GuiMenu::openQuitMenu_static(w, true, false);
                                              } }, "iconSound");
				}
			}
		}

		s->addEntry(_("LAUNCH SCREENSAVER"), false, [s, window]
		    {
			    Window* w = window;
			    window->postToUiThread([w]()
			        {
						w->startScreenSaver();
						w->renderScreenSaver(); });
			    delete s; }, "iconScraper", true);

		if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::PDFEXTRACTION) && Utils::FileSystem::exists(Paths::getUserManualPath()))
		{
			s->addEntry(_("VIEW USER MANUAL"), false, [s, window]
			    {
					GuiImageViewer::showPdf(window, Paths::getUserManualPath());
					delete s; }, "iconManual");
		}
	}

	if (quickAccessMenu)
		s->addGroup(_("QUIT"));

	// Hidden by --no-exit, for setups where ES is the whole session
	if (Settings::getInstance()->getBool("ShowExit"))
	{
		s->addEntry(_("RESTART EMULATIONSTATION"), false, [window]
		    { window->pushGui(new GuiMsgBox(window, _("REALLY RESTART EMULATIONSTATION?"), _("YES"), []
			      { Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART); }, _("NO"), nullptr)); }, "iconRestart");

		s->addEntry(_("QUIT EMULATIONSTATION"), false, [window]
		    { window->pushGui(new GuiMsgBox(window, _("REALLY QUIT?"), _("YES"), []
			      { Utils::Platform::quitES(Utils::Platform::QuitMode::QUIT); }, _("NO"), nullptr)); }, "iconQuit");
	}

	s->addEntry(_("RESTART SYSTEM"), false, [window]
	    { window->pushGui(new GuiMsgBox(window, _("REALLY RESTART?"), _("YES"), []
		      { Utils::Platform::quitES(Utils::Platform::QuitMode::REBOOT); }, _("NO"), nullptr)); }, "iconRestart");

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::SUSPEND))
	{
		s->addEntry(_("SUSPEND SYSTEM"), false, [window, s]
		    { window->pushGui(new GuiMsgBox(window, _("REALLY SUSPEND ?"), _("YES"), [s]
			      { s->close(); ApiSystem::getInstance()->suspend(); }, _("NO"), nullptr)); }, "iconFastShutdown");
	}

	s->addEntry(_("SHUTDOWN SYSTEM"), false, [window]
	    { window->pushGui(new GuiMsgBox(window, _("REALLY SHUTDOWN?"), _("YES"), []
		      { Utils::Platform::quitES(Utils::Platform::QuitMode::SHUTDOWN); }, _("NO"), nullptr)); }, "iconShutdown");

	s->addWithDescription(_("FAST SHUTDOWN SYSTEM"), _("Shutdown without saving metadata."), nullptr, [window]
	    { window->pushGui(new GuiMsgBox(window, _("REALLY SHUTDOWN WITHOUT SAVING METADATA?"), _("YES"), []
		      { Utils::Platform::quitES(Utils::Platform::QuitMode::FAST_SHUTDOWN); }, _("NO"), nullptr)); }, "iconFastShutdown");

	if (quickAccessMenu && animate)
		s->getMenu().animateTo(Vector2f((Renderer::getScreenWidth() - s->getMenu().getSize().x()) / 2, (Renderer::getScreenHeight() - s->getMenu().getSize().y()) / 2));
	else if (quickAccessMenu)
		s->getMenu().setPosition((Renderer::getScreenWidth() - s->getMenu().getSize().x()) / 2, (Renderer::getScreenHeight() - s->getMenu().getSize().y()) / 2);

	window->pushGui(s);
}
