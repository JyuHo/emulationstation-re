#include "HttpApi.h"

// JSON view of the gamelist used by the web API: writes the system and game metadata as
// pretty-printed JSON, imports metadata and media sent back by a client, and resolves a game id
// (the MD5 of its path) to the FileData it designates. The media import picks the extension from
// the MIME type, refuses unsupported combinations, stores the file through the scraper paths and
// saves the gamelist so the new value survives a restart. The localpaths flag controls whether
// media fields are written as absolute paths or as URLs served by the API, and a capability
// object reports the version and the metadata it supports.

#include "utils/Platform.h"
#include "ApiSystem.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "FileData.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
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
void HttpApi::getFileDataJson(const Utils::Json::Value& json, FileData* game, bool localpaths)
{
	std::string id = getFileDataId(game);

	json.getOrAdd("id").setText(id);
	json.getOrAdd("path").setText(game->getPath());
	json.getOrAdd("name").setText(game->getName());

	json.getOrAdd("systemName").setText(game->getSystemName());

	auto meta = game->getMetadata();
	for (const auto& mdd : MetaDataList::getMDD())
	{
		if (mdd.id == MetaDataId::Name)
			continue;

		std::string value = game->getMetadata(mdd.id);
		if (!value.empty())
		{
			if (meta.getType(mdd.id) == MD_PATH && localpaths == false)
				value = "/systems/" + game->getSourceFileData()->getSystemName() + "/games/" + id + "/media/" + mdd.key;

			json.getOrAdd(mdd.id == MetaDataId::ScraperId ? "scraperId" : mdd.key).setText(value);
		}
	}
}

bool HttpApi::ImportFromJson(FileData* file, const std::string& json)
{
	Utils::Json::Document doc;
	if (!doc.parse(json))
		return false;

	bool changed = false;

	MetaDataList& meta = file->getMetadata();

	for (const auto& mdd : MetaDataList::getMDD())
	{
		if (mdd.type == MD_PATH)
			continue;

		std::string key = mdd.key == "id" ? "scraperId" : mdd.key;

		const Utils::Json::Value value = doc.root()[key];
		if (!value.isText())
			continue;

		std::string newValue = value.text();
		std::string currentValue = meta.get(mdd.id);
		if (newValue != currentValue)
		{
			meta.set(mdd.id, newValue);
			changed = true;
		}
	}

	if (changed)
		saveToGamelistRecovery(file);

	return changed;
}

bool HttpApi::ImportMedia(FileData* file, const std::string& mediaType, const std::string& contentType, const std::string& mediaBytes)
{
	std::string extension;
	if (Utils::String::startsWith(contentType, "image/"))
	{
		extension = "." + contentType.substr(6);
		if (extension == ".jpeg")
			extension = ".jpg";
		else if (extension == ".svg+xml")
			extension = ".svg";

	}
	else if (Utils::String::startsWith(contentType, "video/"))
	{
		extension = "." + contentType.substr(6);
		if (extension == ".quicktime")
			extension = ".mov";
	}
	else if (Utils::String::startsWith(contentType, "application/"))
		extension = "." + contentType.substr(12);
	else
		return false;

	for (const auto& mdd : MetaDataList::getMDD())
	{
		if (mdd.key != mediaType || mdd.type != MD_PATH)
			continue;

		if (mdd.id == MetaDataId::Video)
		{
			if (extension != ".mp4" && extension != ".avi" && extension != ".mkv" && extension != ".webm")
				return false;
		}
		else if (mdd.id == MetaDataId::Manual || mdd.id == MetaDataId::Magazine)
		{
			if (extension != ".pdf" && extension != ".cbz")
				return false;
		}
		else if (mdd.id == MetaDataId::Map)
		{
			if (extension != ".jpg" && extension != ".png" && extension != ".gif" && extension != ".pdf" && extension != ".cbz")
				return false;
		}
		else if (extension != ".jpg" && extension != ".png" && extension != ".gif")
			return false;

		std::string path = Scraper::getSaveAsPath(file, mdd.id, extension);

		Utils::FileSystem::writeAllText(path, mediaBytes);
		file->setMetadata(mdd.id, path);
		saveToGamelistRecovery(file);
		return true;
	}

	return false;
}

std::string HttpApi::ToJson(FileData* file, bool localpaths)
{
	if (file->getType() != GAME)
		return "";

	Utils::Json::Document doc;
	getFileDataJson(doc.root(), file, localpaths);
	return doc.toString(INDENTATION);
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

	Utils::Json::Document doc;
	doc.root().setArray();
	for (auto game : files)
		if (game->getType() == GAME)
			getFileDataJson(doc.root().append(), game);

	return doc.toString(INDENTATION);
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
