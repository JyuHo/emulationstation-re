#include "FavoriteMusicManager.h"
#include "Paths.h"
#include "Settings.h"
#include "es_rust_core_audio.h"
#include "es_rust_small_lists.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <fstream>

using Utils::RustText::text;
using Utils::RustText::view;

// The favorite songs of the user, in "favorites.m3u" next to the music: a line "path;name" for each one. Rust reads the
// file and tells its new content (rust/es-utils/src/favorite_songs.rs).
FavoriteMusicManager& FavoriteMusicManager::getInstance()
{
	static FavoriteMusicManager instance;
	return instance;
}

std::string FavoriteMusicManager::getFavoriteMusicFilePath()
{
	return Utils::FileSystem::combine(getFavoriteMusicPath(), "favorites.m3u");
}

std::string FavoriteMusicManager::getFavoriteMusicPath()
{
	std::string path;
	es_audio_favorite_folder(view(Paths::getUserMusicPath()), view(Paths::getMusicPath()), &path, Utils::RustText::append);
	return path;
}

std::vector<std::pair<std::string, std::string>> FavoriteMusicManager::loadFavoriteSongs(const std::string& favoritesFile)
{
	std::vector<std::pair<std::string, std::string>> favorites;
	const std::string content = Utils::FileSystem::readAllText(favoritesFile);
	es_favorite_songs(view(content), &favorites, [](void* out, EsText path, EsText name)
	    { static_cast<decltype(favorites)*>(out)->emplace_back(text(path), text(name)); });
	return favorites;
}

bool FavoriteMusicManager::saveSongToFavorites(const std::string& path, const std::string& name)
{
	return change(path, name, true);
}

// Without songs left, the music of the favorites is turned off
bool FavoriteMusicManager::removeSongFromFavorites(const std::string& path, const std::string& name)
{
	return change(path, name, false);
}

bool FavoriteMusicManager::change(const std::string& path, const std::string& name, bool isFavorite)
{
	const std::string file = getFavoriteMusicFilePath();
	std::string content;
	if (!es_favorite_songs_change(view(Utils::FileSystem::readAllText(file)), view(path), view(name), isFavorite, &content, Utils::RustText::append))
		return false;

	if (!content.empty())
	{
		std::ofstream stream(file, std::ios::trunc);
		stream << content;
		return stream.good();
	}

	Utils::FileSystem::removeFile(file);
	if (Settings::getInstance()->setBool("audio.useFavoriteMusic", false))
		Settings::getInstance()->saveFile();
	return true;
}
