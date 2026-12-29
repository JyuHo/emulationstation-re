#include "HttpApi.h"

// JSON view of the gamelist used by the web API: writes the system and game metadata as
// pretty-printed JSON, imports metadata and media sent back by a client, and resolves a game id
// (the MD5 of its path) to the FileData it designates. The media import picks the extension from
// the MIME type, refuses unsupported combinations (rust/es-utils/src/web_games.rs), stores the file through the scraper paths and
// saves the gamelist so the new value survives a restart. The localpaths flag controls whether
// media fields are written as absolute paths or as URLs served by the API, and a capability
// object reports the version and the metadata it supports.

#include "es_rust_web_games.h"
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
#include "utils/md5.h"
#include "scrapers/Scraper.h"
#include <unordered_map>

// Spaces for each level of the answers
static const int INDENTATION = 4;

void HttpApi::getSystemDataJson(const Utils::Json::Value& json, SystemData* sys, bool localpaths)
{
	json.getOrAdd("name").setText(sys->getName());
	json.getOrAdd("fullname").setText(sys->getFullName());

	json.getOrAdd("hardwareType").setText(sys->getSystemMetadata().hardwareType);
	json.getOrAdd("manufacturer").setText(sys->getSystemMetadata().manufacturer);

	if (sys->getSystemMetadata().releaseYear != 0)
	{
		json.getOrAdd("releaseYear").setInteger(sys->getSystemMetadata().releaseYear);
	}

	json.getOrAdd("theme").setText(sys->getThemeFolder());

	auto exts = sys->getExtensions();
	if (exts.size() > 0)
	{
		const Utils::Json::Value extensions = json.getOrAdd("extensions");
		for (const auto& ext : exts)
			extensions.append().setText(ext);
	}

	json.getOrAdd("visible").setText(sys->isVisible() ? "true" : "false");

	if (!sys->getSystemEnvData()->mGroup.empty())
	{
		json.getOrAdd("group").setText(sys->getSystemEnvData()->mGroup);
	}

	json.getOrAdd("collection").setText(sys->isCollection() ? "true" : "false");
	json.getOrAdd("gamesystem").setText(sys->isGameSystem() ? "true" : "false");
	json.getOrAdd("groupsystem").setText(sys->isGroupSystem() ? "true" : "false");

	GameCountInfo* info = sys->getGameCountInfo();

	json.getOrAdd("totalGames").setInteger(info->totalGames);
	json.getOrAdd("visibleGames").setInteger(info->visibleGames);
	json.getOrAdd("favoriteGames").setInteger(info->favoriteCount);
	json.getOrAdd("playedGames").setInteger(info->gamesPlayed);
	json.getOrAdd("hiddenGames").setInteger(info->hiddenCount);
	json.getOrAdd("mostPlayedGame").setText(info->mostPlayed);

	auto theme = sys->getTheme();
	if (theme != nullptr)
	{
		const ThemeData::ThemeElement* elem = theme->getElement("system", "logo", "image");
		if (elem && elem->has("path")) {
		  if(localpaths) {
			  json.getOrAdd("logo").setText(elem->get<std::string>("path"));
		  } else {
			  json.getOrAdd("logo").setText(("/systems/" + sys->getName() + "/logo"));
		  }
		}
	}
}

std::string HttpApi::getSystemList()
{
	Utils::Json::Document doc;
	doc.root().setArray();
	for (auto sys : SystemData::sSystemVector)
		getSystemDataJson(doc.root().append(), sys);

	return doc.toString(INDENTATION);
}

std::string HttpApi::getFileDataId(FileData* game)
{
	MD5 md5;
	md5.update(game->getPath().c_str(), game->getPath().size());
	md5.finalize();
	return md5.hexdigest();
}

FileData* HttpApi::findFileData(SystemData* system, const std::string& id)
{
	std::stack<FolderData*> stack;
	stack.push(system->getRootFolder());

	while (stack.size())
	{
		FolderData* current = stack.top();
		stack.pop();

		for (auto it : current->getChildren())
		{			
			if (it->getType() == FOLDER)
				stack.push((FolderData*)it);
			else if (getFileDataId(it) == id)
				return it;
		}
	}

	return nullptr;
}

// Only for a game: a folder has nothing to give
static void describe(EsWebGames* games, FileData* game, const std::string& id, bool localpaths)
{
	using Utils::RustText::view;

	const std::string path = game->getPath();
	const std::string name = game->getName();
	const std::string system = game->getSystemName();
	const std::string source = game->getSourceFileData()->getSystemName();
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
	Utils::Json::Document doc;
	getSystemDataJson(doc.root(), system, localpaths);
	return doc.toString(INDENTATION);
}

std::string HttpApi::getSystemGames(SystemData* system)
{
	std::vector<FileData*> files;

	std::stack<FolderData*> stack;
	stack.push(system->getRootFolder());

	while (stack.size())
	{
		FolderData* current = stack.top();
		stack.pop();

		for (auto it : current->getChildren())
		{
			files.push_back(it);
			if (it->getType() == FOLDER)
				stack.push((FolderData*)it);
		}
	}

	EsWebGames* games = es_web_games_new(true);
	for (auto game : files)
		if (game->getType() == GAME)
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
	Utils::Json::Document doc;
	const Utils::Json::Value json = doc.root();

	json.getOrAdd("Version").setText(ApiSystem::getInstance()->getVersion());

	// MetaDataId::SortName is disabled in this EmulationStation
	json.getOrAdd("SortName").setBoolean(false);

	// POST /launch fires the game-selected event
	json.getOrAdd("GameSelectedOnLaunch").setBoolean(true);

	//	:
	// add capability info for web client 
	//	:

	return doc.toString(INDENTATION);
}
