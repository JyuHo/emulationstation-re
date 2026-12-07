#include "guis/GuiMenuInternal.h"

// Frontend music and navigation sound settings.
//
// Volume rows are only shown when the platform exposes a mixer. Music switches update the audio
// manager immediately, not just on close, and the favorite playlist switch falls back to off
// when the saved file no longer exists.

void GuiMenuPages::openSoundSettings()
{
	auto s = new GuiSettings(mWindow, _("SOUND SETTINGS").c_str());

	if (VolumeControl::getInstance()->isAvailable())
	{
		s->addGroup(_("VOLUME"));

		// volume
		auto volume = std::make_shared<SliderComponent>(mWindow, 0.f, 100.f, 1.f, "%");
		volume->setValue((float)VolumeControl::getInstance()->getVolume());
		volume->setOnValueChanged([](const float& newVal)
		    { VolumeControl::getInstance()->setVolume((int)Math::round(newVal)); });
		s->addWithLabel(_("SYSTEM VOLUME"), volume);
		s->addSaveFunc([volume]
		    {
			VolumeControl::getInstance()->setVolume((int)Math::round(volume->getValue()));
			SystemConf::getInstance()->set("audio.volume", std::to_string((int)round(volume->getValue()))); });

		// Music Volume
		auto musicVolume = std::make_shared<SliderComponent>(mWindow, 0.f, 100.f, 1.f, "%");
		musicVolume->setValue(Settings::getInstance()->getInt("MusicVolume"));
		musicVolume->setOnValueChanged([](const float& newVal)
		    { Settings::getInstance()->setInt("MusicVolume", (int)round(newVal)); });
		s->addWithLabel(_("MUSIC VOLUME"), musicVolume);

		s->addSwitch(_("SHOW OVERLAY WHEN VOLUME CHANGES"), "VolumePopup", true);
	}

	s->addGroup(_("MUSIC"));

	s->addSwitch(_("FRONTEND MUSIC"), "audio.bgmusic", true, []
	    {
		if (Settings::getInstance()->getBool("audio.bgmusic"))
			AudioManager::getInstance()->playRandomMusic();
		else
			AudioManager::getInstance()->stopMusic(); });

	s->addSwitch(_("DISPLAY SONG TITLES"), "audio.display_titles", true);

	// how long to display the song titles?
	auto titles_time = std::make_shared<SliderComponent>(mWindow, 2.f, 120.f, 2.f, "s");
	titles_time->setValue(Settings::getInstance()->getInt("audio.display_titles_time"));
	s->addWithLabel(_("SONG TITLE DISPLAY DURATION"), titles_time);
	s->addSaveFunc([titles_time]
	    { Settings::getInstance()->setInt("audio.display_titles_time", (int)Math::round(titles_time->getValue())); });

	s->addSwitch(_("ONLY PLAY SYSTEM-SPECIFIC MUSIC FOLDER"), "audio.persystem", true, []
	    { AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme(), true); });
	s->addSwitch(_("PLAY SYSTEM-SPECIFIC MUSIC"), "audio.thememusics", true, []
	    { AudioManager::getInstance()->changePlaylist(ViewController::get()->getState().getSystem()->getTheme(), true); });
	s->addSwitch(_("LOWER MUSIC WHEN PLAYING VIDEO"), "VideoLowersMusic", true);

	auto favoriteSwitch = std::make_shared<SwitchComponent>(mWindow);
	std::string favoritesFile = FavoriteMusicManager::getFavoriteMusicFilePath();
	bool hasFavorites = false;
	if (Utils::FileSystem::exists(favoritesFile))
	{
		auto favorites = FavoriteMusicManager::loadFavoriteSongs(favoritesFile);
		hasFavorites = !favorites.empty();
	}
	bool shouldUseFavorites = Settings::getInstance()->getBool("audio.useFavoriteMusic") && hasFavorites;
	if (Settings::getInstance()->getBool("audio.useFavoriteMusic") && !hasFavorites)
	{
		Settings::getInstance()->setBool("audio.useFavoriteMusic", false);
		Settings::getInstance()->saveFile();
	}
	favoriteSwitch->setState(shouldUseFavorites);
	s->addWithDescription(_("PLAY ONLY SONGS FROM YOUR FAVORITES PLAYLIST"), "", favoriteSwitch, nullptr);
	s->addSaveFunc([favoriteSwitch, hasFavorites]()
	    {
        bool useFavorite = favoriteSwitch->getState();
        if (useFavorite && !hasFavorites)
        {
            useFavorite = false;
        }
        Settings::getInstance()->setBool("audio.useFavoriteMusic", useFavorite);
        Settings::getInstance()->saveFile();
        AudioManager::getInstance()->playRandomMusic(useFavorite); });

	s->addEntry(_("SELECTION OF FAVORITE SONGS"), true, [this]
	    { GuiFavoriteMusicSelector::openSelectFavoriteSongs(mWindow, false, true); });

	s->addGroup(_("SOUNDS"));

	s->addSwitch(_("ENABLE NAVIGATION SOUNDS"), "EnableSounds", true, []
	    {
		if (Settings::getInstance()->getBool("EnableSounds") && PowerSaver::getMode() == PowerSaver::INSTANT)
		{
			Settings::getInstance()->setPowerSaverMode("default");
			PowerSaver::init();
		} });

	s->addSwitch(_("ENABLE VIDEO PREVIEW AUDIO"), "VideoAudio", true);

	mWindow->pushGui(s);
}
