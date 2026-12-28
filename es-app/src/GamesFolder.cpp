#include "GamesFolder.h"

#include "Paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

EsGamePlaces GamesFolder::places()
{
	return { view(Paths::getHomePath()), view(Paths::getChosenRomsPath()), view(Paths::getDefaultRomsPath()) };
}

std::string GamesFolder::ofSystem(const std::string& written)
{
	const EsGamePlaces folders = places();
	std::string path;
	es_games_folder(&folders, view(written), &path, append);
	return path;
}

std::string GamesFolder::gameOfLine(const std::string& line)
{
	const EsGamePlaces folders = places();
	std::string path;
	if (es_collection_game(&folders, view(line), &path, append))
		return path;
	// it can be relative to home: the collection can be used on another computer
	return Utils::FileSystem::resolveRelativePath(line, Paths::getRootPath(), true);
}

std::string GamesFolder::lineOfGame(const std::string& path)
{
	const EsGamePlaces folders = places();
	std::string line;
	if (es_collection_written(&folders, view(path), &line, append))
		return line;
	return Utils::FileSystem::createRelativePath(path, Paths::getRootPath(), true);
}

static bool isLost(void* /*context*/, EsText line) noexcept
{
	const std::string game = GamesFolder::gameOfLine(Utils::RustText::text(line));
	return !Utils::FileSystem::isDirectory(Utils::FileSystem::getParent(game));
}

std::string GamesFolder::keepLost(const std::string& file, const std::string& lines)
{
	std::string kept;
	es_collection_keep_lost(view(Utils::FileSystem::readAllText(file)), view(lines), nullptr, isLost, &kept, append);
	return kept;
}
