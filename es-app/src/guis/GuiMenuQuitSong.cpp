// The rows of the quick access menu about the song that is played: skip it, or put it in the favorites.
// The menu is made again after each one, so that it shows the song that is played then.
#include "guis/GuiMenuInternal.h"

#include "es_rust_small_lists.h"
#include "utils/RustText.h"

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

	std::vector<EsText> favoritePaths;
	for (const auto& fav : favorites)
		favoritePaths.push_back(Utils::RustText::view(fav.first));
	const bool inFavorites = es_favorite_has({ favoritePaths.data(), favoritePaths.size() }, Utils::RustText::view(currentSongPath));

	std::string fileNameWithoutExt;
	es_song_name(Utils::RustText::view(currentSongPath), &fileNameWithoutExt, Utils::RustText::append);

	if (inFavorites)
	{
		s->addWithDescription(_("REMOVE CURRENT SONG FROM THE FAVORITES PLAYLIST"), "", nullptr, [s, window, currentSongPath, fileNameWithoutExt]()
		    {
			Window* w = window;
			if (FavoriteMusicManager::getInstance().removeSongFromFavorites(currentSongPath, fileNameWithoutExt))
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
			if (FavoriteMusicManager::getInstance().saveSongToFavorites(currentSongPath, fileNameWithoutExt))
			{
				Settings::getInstance()->saveFile();
				AudioManager::getInstance()->playRandomMusic(true);
				delete s;
				GuiMenu::openQuitMenu_static(w, true, false);
			} }, "iconSound");
	}
}
