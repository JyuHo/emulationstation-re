#include "guis/GuiMenuInternal.h"

// Frontend music and navigation sound settings. Rust describes the rows (rust/es-utils/src/settings_page/sound.rs),
// except these two.
namespace
{
	void addSystemVolume(Window* window, GuiSettings* s)
	{
		auto volume = std::make_shared<SliderComponent>(window, 0.f, 100.f, 1.f, "%");
		volume->setValue((float)VolumeControl::getInstance()->getVolume());
		volume->setOnValueChanged([](const float& newVal)
		    { VolumeControl::getInstance()->setVolume((int)Math::round(newVal)); });
		s->addWithLabel(_("SYSTEM VOLUME"), volume);
		s->addSaveFunc([volume]
		    {
			VolumeControl::getInstance()->setVolume((int)Math::round(volume->getValue()));
			SystemConf::getInstance()->set("audio.volume", std::to_string((int)round(volume->getValue()))); });
	}

	// Falls back to off when the file of the favorites has no song any more
	void addOnlyFavorites(Window* window, GuiSettings* s)
	{
		auto favoriteSwitch = std::make_shared<SwitchComponent>(window);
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
	        const bool useFavorite = favoriteSwitch->getState() && hasFavorites;
	        Settings::getInstance()->setBool("audio.useFavoriteMusic", useFavorite);
	        Settings::getInstance()->saveFile();
	        AudioManager::getInstance()->playRandomMusic(useFavorite); });
	}
}   // namespace

void GuiMenuPages::openSoundSettings()
{
	auto s = new GuiSettings(mWindow, _("SOUND SETTINGS").c_str());

	s->addPart(EsSettingsPart::Sound, { .open = [this, s](EsRowAction action)
	                                      {
		if (action == EsRowAction::SystemVolume)
			addSystemVolume(mWindow, s);
		else if (action == EsRowAction::OnlyFavorites)
			addOnlyFavorites(mWindow, s);
		else
			GuiFavoriteMusicSelector::openSelectFavoriteSongs(mWindow, false, true); } });

	mWindow->pushGui(s);
}
