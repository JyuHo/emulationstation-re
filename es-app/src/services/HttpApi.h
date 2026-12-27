#pragma once

#include "utils/JsonValue.h"

#include <string>

class SystemData;
class FileData;

class HttpApi
{
public:
	static std::string getCaps();
	static std::string getSystemList();
	static std::string getSystemGames(SystemData* system);

	static std::string getRunnningGameInfo();
	static std::string getRunningGameAchievements();

	static std::string ToJson(SystemData* system, bool localpaths = false);
	static std::string ToJson(FileData* file, bool localpaths = false);

	static FileData*   findFileData(SystemData* system, const std::string& id);

	static bool ImportFromJson(FileData* file, const std::string& json);

	static bool ImportMedia(FileData* file, const std::string& mediaType, const std::string& contentType, const std::string& mediaBytes);
	

private:
	static std::string getFileDataId(FileData* game);
	static void getFileDataJson(const Utils::Json::Value& json, FileData* game, bool localpaths = false);
	static void getSystemDataJson(const Utils::Json::Value& json, SystemData* sys, bool localpaths = false);
};
