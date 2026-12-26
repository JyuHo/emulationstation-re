// The rows of the quick access menu about the song that is played: skip it, or put it in the favorites.
// The menu is made again after each one, so that it shows the song that is played then.
#include "guis/GuiMenuInternal.h"

void GuiMenu::addSongEntries(Window* window, GuiSettings* s)
{
	std::string songName = AudioManager::getInstance()->getSongName();
	std::string currentSongPath = AudioManager::getInstance()->getCurrentSongPath();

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
