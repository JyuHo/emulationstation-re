#include "guis/GuiFavoriteMusicSelector.h"

#include "FavoriteMusicManager.h"
#include "LocaleES.h"
#include "Paths.h"
#include "components/SwitchComponent.h"
#include "es_rust_small_lists.h"
#include "guis/GuiSettings.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "Window.h"

#include <set>

namespace
{
	struct Songs
	{
		std::vector<std::string> files;
		std::vector<std::string> names;
		std::vector<size_t> order;
	};

	void addSongs(Songs& songs, const std::string& folder)
	{
		if (folder.empty() || !Utils::FileSystem::exists(folder))
			return;

		for (const auto& file : Utils::FileSystem::getDirContent(folder, false))
		{
			if (Utils::FileSystem::isDirectory(file))
				addSongs(songs, file);
			else if (Utils::FileSystem::isAudio(file))
			{
				std::string name;
				es_song_name(Utils::RustText::view(file), &name, Utils::RustText::append);
				songs.files.push_back(file);
				songs.names.push_back(name);
			}
		}
	}

	Songs findSongs()
	{
		Songs songs;
		addSongs(songs, Paths::getUserMusicPath());
		addSongs(songs, Paths::getMusicPath());

		const auto names = Utils::RustText::views(songs.names);
		es_songs_order({ names.data(), names.size() }, &songs, [](void* songs, size_t place)
		    { static_cast<Songs*>(songs)->order.push_back(place); });
		return songs;
	}

	void keep(const std::string& file, const std::string& name, bool isFavorite)
	{
		auto& favorites = FavoriteMusicManager::getInstance();
		if (isFavorite)
			favorites.saveSongToFavorites(file, name);
		else
			favorites.removeSongFromFavorites(file, name);
	}
}   // namespace

void GuiFavoriteMusicSelector::open(Window* window)
{
	auto* page = new GuiSettings(window, _("FAVORITE SONGS"));
	page->setCloseButton("select");

	std::set<std::string> favorites;
	for (const auto& song : FavoriteMusicManager::loadFavoriteSongs(FavoriteMusicManager::getFavoriteMusicFilePath()))
		favorites.insert(song.first);

	const Songs songs = findSongs();
	for (const size_t place : songs.order)
	{
		const std::string& file = songs.files[place];
		const std::string& name = songs.names[place];

		auto choice = std::make_shared<SwitchComponent>(window);
		choice->setState(favorites.contains(file));
		page->addWithDescription(name, "", choice, nullptr);
		page->addSaveFunc([choice, file, name]
		    { keep(file, name, choice->getState()); });
	}

	auto& menu = page->getMenu();
	menu.setPosition((Renderer::getScreenWidth() - menu.getSize().x()) / 2, (Renderer::getScreenHeight() - menu.getSize().y()) / 2);
	window->pushGui(page);
}
