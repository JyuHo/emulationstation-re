// Parsing of the Libretro lobby JSON: the optional fields of each entry are copied only when they
// have the expected type, the local file is looked up by CRC then by name, and the entries are
// sorted so that a matching CRC and an available core come first.
#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "es_rust_panel.h"
#include "utils/JsonDocument.h"
#include "utils/JsonLoose.h"
#include "utils/StringUtil.h"

#include <string>
#include <utility>
#include <vector>

bool GuiNetPlay::populateFromJson(const std::string json)   // NOLINT(performance-unnecessary-value-param)
{
	Utils::Json::Document doc;
	if (!doc.parse(json) || !doc.root().isArray())
	{
		std::string err = std::string("GuiNetPlay - Error parsing JSON. \n\t");
		LOG(LogError) << err;
		mThreadFinished = true;   // else the menu waits forever
		return false;
	}

	bool netPlayShowOnlyRelayServerGames = Settings::NetPlayShowOnlyRelayServerGames();

	std::vector<LobbyAppEntry> entries;
	entries.reserve(doc.root().size());

	for (const Utils::Json::Value& item : doc.root().children())
	{
		const Utils::Json::Value fields = item["fields"];
		if (!fields.isObject())
			continue;

		LobbyAppEntry game = {};
		game.isCrcValid = false;

		game.host_method = Utils::Json::smallInteger(fields["host_method"]);
		if (netPlayShowOnlyRelayServerGames && game.host_method != 3)
			continue;

		game.core_name = fields["core_name"].text();
		FileData* file = nullptr;

		if (fields["game_crc"].isText() && fields["game_crc"].text() != "00000000")
			file = getFileData(Utils::String::toUpper(fields["game_crc"].text()), true, game.core_name);

		if (file == nullptr && fields["game_name"].isText())
		{
			file = getFileData(fields["game_name"].text(), false, game.core_name);
			if (file != nullptr)
				file->checkCrc32();
		}

		game.fileData = file;

		game.username = fields["username"].text();
		game.game_crc = fields["game_crc"].text();
		if (file != nullptr)
		{
			std::string fileCRC = file->getMetadata(MetaDataId::Crc32);
			if (game.game_crc == fileCRC)
				game.isCrcValid = true;
		}

		game.mitm_ip = fields["mitm_ip"].text();
		game.subsystem_name = fields["subsystem_name"].text();
		game.frontend = fields["frontend"].text();
		game.created = fields["created"].text();
		game.ip = fields["ip"].text();
		game.updated = fields["updated"].text();
		game.country = fields["country"].text();
		game.has_password = fields["has_password"].boolean();
		game.game_name = fields["game_name"].text();
		game.has_spectate_password = fields["has_spectate_password"].boolean();
		game.mitm_port = Utils::Json::smallInteger(fields["mitm_port"]);
		game.mitm_session = fields["mitm_session"].text();
		game.fixed = fields["fixed"].boolean();
		game.retroarch_version = fields["retroarch_version"].text();
		game.port = Utils::Json::smallInteger(fields["port"]);
		game.coreExists = coreExists(file, game.core_name);

		entries.push_back(std::move(game));
	}

	std::vector<EsLobbyGame> games;
	for (const auto& entry : entries)
		games.push_back({ entry.isCrcValid, entry.coreExists });

	std::vector<size_t> order;
	es_lobby_order({ games.data(), games.size() }, &order, [](void* out, size_t place)
	    { static_cast<std::vector<size_t>*>(out)->push_back(place); });

	std::vector<LobbyAppEntry> sorted;
	sorted.reserve(entries.size());
	for (const size_t place : order)
		sorted.push_back(std::move(entries[place]));

	mLobbyEntries = std::move(sorted);
	//	populateList();

	mThreadFinished = true;
	return true;
}
