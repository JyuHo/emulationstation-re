// Parsing of the Libretro lobby JSON: the optional fields of each entry are copied only when they
// have the expected type, the local file is looked up by CRC then by name, and the entries are
// sorted so that a matching CRC and an available core come first.
#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "SortOrders.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <string>
#include <vector>

bool GuiNetPlay::populateFromJson(const std::string json)   // NOLINT(performance-unnecessary-value-param)
{
	rapidjson::Document doc;
	doc.Parse(json.c_str());

	if (doc.HasParseError())
	{
		std::string err = std::string("GuiNetPlay - Error parsing JSON. \n\t");
		LOG(LogError) << err;
		mThreadFinished = true;   // else the menu waits forever
		return false;
	}

	bool netPlayShowOnlyRelayServerGames = Settings::NetPlayShowOnlyRelayServerGames();

	std::vector<LobbyAppEntry> entries;
	const rapidjson::Value& items = Utils::Json::array(doc);
	entries.reserve(items.Size());

	for (auto& item : items.GetArray())
	{
		const rapidjson::Value& fields = Utils::Json::member(item, "fields");
		if (mClosed)
			break;

		if (!fields.IsObject())
			continue;

		// if (fields.HasMember("has_password") && fields["has_password"].IsBool() && fields["has_password"].GetBool())
		//		continue;

		LobbyAppEntry game = {};
		game.isCrcValid = false;

		if (fields.HasMember("host_method") && fields["host_method"].IsInt())
			game.host_method = fields["host_method"].GetInt();

		if (netPlayShowOnlyRelayServerGames && game.host_method != 3)
			continue;

		if (fields.HasMember("core_name") && fields["core_name"].IsString())
			game.core_name = fields["core_name"].GetString();

		FileData* file = nullptr;

		if (fields.HasMember("game_crc") && fields["game_crc"].IsString() && fields["game_crc"] != "00000000")
			file = getFileData(Utils::String::toUpper(fields["game_crc"].GetString()), true, game.core_name);

		if (file == nullptr && fields.HasMember("game_name") && fields["game_name"].IsString())
		{
			file = getFileData(fields["game_name"].GetString(), false, game.core_name);
			if (file != nullptr)
				file->checkCrc32();
		}

		game.fileData = file;

		if (fields.HasMember("username") && fields["username"].IsString())
			game.username = fields["username"].GetString();

		if (fields.HasMember("game_crc") && fields["game_crc"].IsString())
			game.game_crc = fields["game_crc"].GetString();

		if (file != nullptr)
		{
			std::string fileCRC = file->getMetadata(MetaDataId::Crc32);
			if (game.game_crc != "00000000" && game.game_crc == fileCRC)
				game.isCrcValid = true;
		}

		if (fields.HasMember("mitm_ip") && fields["mitm_ip"].IsString())
			game.mitm_ip = fields["mitm_ip"].GetString();

		if (fields.HasMember("subsystem_name") && fields["subsystem_name"].IsString())
			game.subsystem_name = fields["subsystem_name"].GetString();

		if (fields.HasMember("frontend") && fields["frontend"].IsString())
			game.frontend = fields["frontend"].GetString();

		if (fields.HasMember("created") && fields["created"].IsString())
			game.created = fields["created"].GetString();

		if (fields.HasMember("ip") && fields["ip"].IsString())
			game.ip = fields["ip"].GetString();

		if (fields.HasMember("updated") && fields["updated"].IsString())
			game.updated = fields["updated"].GetString();

		if (fields.HasMember("country") && fields["country"].IsString())
			game.country = fields["country"].GetString();

		if (fields.HasMember("has_password") && fields["has_password"].IsBool())
			game.has_password = fields["has_password"].GetBool();

		if (fields.HasMember("game_name") && fields["game_name"].IsString())
			game.game_name = fields["game_name"].GetString();

		if (fields.HasMember("has_spectate_password") && fields["has_spectate_password"].IsBool())
			game.has_spectate_password = fields["has_spectate_password"].GetBool();

		if (fields.HasMember("mitm_port") && fields["mitm_port"].IsInt())
			game.mitm_port = fields["mitm_port"].GetInt();

		if (fields.HasMember("mitm_session") && fields["mitm_session"].IsString())
			game.mitm_session = fields["mitm_session"].GetString();

		if (fields.HasMember("fixed") && fields["fixed"].IsBool())
			game.fixed = fields["fixed"].GetBool();

		if (fields.HasMember("retroarch_version") && fields["retroarch_version"].IsString())
			game.retroarch_version = fields["retroarch_version"].GetString();

		if (fields.HasMember("port") && fields["port"].IsInt())
			game.port = fields["port"].GetInt();

		game.coreExists = coreExists(file, game.core_name);

		entries.push_back(std::move(game));
	}

	std::sort(entries.begin(), entries.end(), [](const LobbyAppEntry& a, const LobbyAppEntry& b)
	    { return LobbyOrder{ a.isCrcValid, a.coreExists } < LobbyOrder{ b.isCrcValid, b.coreExists }; });

	mLobbyEntries = std::move(entries);
	//	populateList();

	mThreadFinished = true;
	return true;
}
