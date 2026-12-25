#include "GameIdentity.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace GameIdentity
{
	static std::string read(EsGameId kind, const std::string& path)
	{
		std::string id;
		es_game_id(kind, Utils::RustText::view(path), &id, Utils::RustText::append);
		return id;
	}

	std::string dolphinGameId(const std::string& path)
	{
		return read(ES_GAME_ID_DOLPHIN, path);
	}

	std::string ps2Serial(const std::string& path)
	{
		return read(ES_GAME_ID_PLAYSTATION_2, path);
	}

	std::string ps1Serial(const std::string& path)
	{
		return read(ES_GAME_ID_PLAYSTATION, path);
	}

	std::string pspStatePrefix(const std::string& path)
	{
		return read(ES_GAME_ID_PSP, path);
	}

	std::string n3dsProgramId(const std::string& path)
	{
		return read(ES_GAME_ID_NINTENDO_3DS, path);
	}
}   // namespace GameIdentity
