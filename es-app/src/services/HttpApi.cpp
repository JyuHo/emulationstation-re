#include "HttpApi.h"

// JSON view of the gamelist used by the web API: writes the system and game metadata as
// pretty-printed JSON, imports metadata and media sent back by a client, and resolves a game id
// (the MD5 of its path) to the FileData it designates. The media import picks the extension from
// the MIME type, refuses unsupported combinations (rust/es-utils/src/web_games.rs), stores the file through the scraper paths and
// saves the gamelist so the new value survives a restart. The localpaths flag controls whether
// media fields are written as absolute paths or as URLs served by the API, and a capability
// object reports the version and the metadata it supports.

#include "es_rust_web_games.h"
#include "services/WebGamesHost.h"
#include "utils/Platform.h"
#include "ApiSystem.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "FileData.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "scrapers/Scraper.h"
#include <unordered_map>
#include <vector>

using Utils::RustText::addItem;
using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	struct SystemHolder
	{
		std::vector<EsText> extensions;
		std::string logo;
		EsWebSystem data;
	};

	void fillSystem(SystemData* sys, SystemHolder& holder)
	{
		holder.extensions.clear();
		holder.extensions.reserve(sys->getExtensions().size());
		for (const auto& extension : sys->getExtensions())
			holder.extensions.push_back(view(extension));

		holder.logo.clear();
		bool hasLogo = false;
		auto theme = sys->getTheme();
		if (theme != nullptr)
		{
			const ThemeData::ThemeElement* elem = theme->getElement("system", "logo", "image");
			if (elem && elem->has("path"))
			{
				hasLogo = true;
				holder.logo = elem->get<std::string>("path");
			}
		}

		const SystemMetadata& meta = sys->getSystemMetadata();
		GameCountInfo* info = sys->getGameCountInfo();
		holder.data = { view(sys->getName()), view(sys->getFullName()), view(meta.hardwareType), view(meta.manufacturer),
			meta.releaseYear, view(sys->getThemeFolder()), { holder.extensions.data(), holder.extensions.size() }, sys->isVisible(),
			view(sys->getSystemEnvData()->mGroup), sys->isCollection(), sys->isGameSystem(), sys->isGroupSystem(), info->totalGames,
			info->visibleGames, info->favoriteCount, info->gamesPlayed, info->hiddenCount, view(info->mostPlayed), hasLogo, view(holder.logo) };
	}

	std::string systemDescription(SystemData* sys, bool localpaths)
	{
		SystemHolder holder;
		fillSystem(sys, holder);
		std::string text;
		es_web_system_json(&holder.data, localpaths, &text, append);
		return text;
	}
}   // namespace

std::string HttpApi::getSystemList()
{
	std::vector<SystemData*> systems(SystemData::sSystemVector.cbegin(), SystemData::sSystemVector.cend());
	std::vector<SystemHolder> holders(systems.size());
	std::vector<EsWebSystem> data;
	data.reserve(systems.size());
	for (size_t i = 0; i < systems.size(); ++i)
	{
		fillSystem(systems[i], holders[i]);
		data.push_back(holders[i].data);
	}

	std::string text;
	es_web_system_list_json(data.data(), data.size(), false, &text, append);
	return text;
}

std::string HttpApi::getFileDataId(FileData* game)
{
	if (game == nullptr)
		return "";

	std::string id;
	es_web_game_id(view(game->getPath()), &id, append);
	return id;
}

FileData* HttpApi::findFileData(SystemData* system, const std::string& id)
{
	if (system == nullptr || system->getRootFolder() == nullptr)
		return nullptr;

	const EsWebGameTreeHost host = webGameTreeHost();
	return static_cast<FileData*>(es_web_find_file_by_id(&host, system->getRootFolder(), view(id)));
}

// Only for a game: a folder has nothing to give
static void describe(EsWebGames* games, FileData* game, const std::string& id, bool localpaths)
{
	using Utils::RustText::view;

	const FileData* sourceData = game->getSourceFileData();
	const std::string path = game->getPath();
	const std::string name = game->getName();
	const std::string system = game->getSystemName();
	const std::string source = sourceData != nullptr ? sourceData->getSystemName() : "";
	const EsWebGame described = { view(id), view(path), view(name), view(system), view(source) };
	es_web_games_add(games, &described, localpaths, game, [](const void* of, uint8_t field, void* out, EsAppend append) noexcept
	    {
		const std::string value = static_cast<const FileData*>(of)->getMetadata(static_cast<MetaDataId>(field));
		append(out, view(value).data, value.size()); });
}

static std::string finish(EsWebGames* games)
{
	std::string text;
	es_web_games_finish(games, &text, Utils::RustText::append);
	return text;
}

namespace
{
	struct Change
	{
		MetaDataList& meta;
		bool isChanged;
	};
}   // namespace

bool HttpApi::ImportFromJson(FileData* file, const std::string& json)
{
	Change change = { file->getMetadata(), false };
	es_web_game_read(Utils::RustText::view(json), &change, [](void* out, uint8_t field, EsText text) noexcept
	    {
		auto& game = *static_cast<Change*>(out);
		const auto id = static_cast<MetaDataId>(field);
		const std::string value = Utils::RustText::text(text);
		if (value == game.meta.get(id))
			return;

		game.meta.set(id, value);
		game.isChanged = true; });

	if (change.isChanged)
		saveToGamelistRecovery(file);

	return change.isChanged;
}

bool HttpApi::ImportMedia(FileData* file, const std::string& mediaType, const std::string& contentType, const std::string& mediaBytes)
{
	std::string extension;
	const int field = es_web_game_media(Utils::RustText::view(mediaType), Utils::RustText::view(contentType), &extension, Utils::RustText::append);
	if (field < 0)
		return false;

	const auto id = static_cast<MetaDataId>(field);
	const std::string path = Scraper::getSaveAsPath(file, id, extension);
	Utils::FileSystem::writeAllText(path, mediaBytes);
	file->setMetadata(id, path);
	saveToGamelistRecovery(file);
	return true;
}

std::string HttpApi::ToJson(FileData* file, bool localpaths)
{
	if (file->getType() != GAME)
		return "";

	EsWebGames* game = es_web_games_new(false);
	describe(game, file, getFileDataId(file), localpaths);
	return finish(game);
}

std::string HttpApi::ToJson(SystemData* system, bool localpaths)
{
	return systemDescription(system, localpaths);
}

std::string HttpApi::getSystemGames(SystemData* system)
{
	EsWebGames* games = es_web_games_new(true);
	if (system == nullptr || system->getRootFolder() == nullptr)
		return finish(games);

	const EsWebGameTreeHost host = webGameTreeHost();
	std::vector<FileData*> files;
	es_web_list_files(&host, system->getRootFolder(), &files, [](void* out, void* file) noexcept
	    { static_cast<std::vector<FileData*>*>(out)->push_back(static_cast<FileData*>(file)); });

	for (FileData* game : files)
		if (game != nullptr && game->getType() == GAME)
			describe(games, game, getFileDataId(game), false);

	return finish(games);
}

std::string HttpApi::getRunnningGameInfo()
{
	auto file = FileData::GetRunningGame();
	if (file == nullptr)
		return "";

	return ToJson(file);
}

std::string HttpApi::getCaps()
{
	std::string caps;
	es_web_caps(Utils::RustText::view(ApiSystem::getInstance()->getVersion()), &caps, Utils::RustText::append);
	return caps;
}
