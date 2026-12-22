#include "MameNames.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "Log.h"
#include <pugixml/src/pugixml.hpp>
#include "utils/StringUtil.h"
#include <string.h>

static ArcadeRomType& operator|=(ArcadeRomType& a, ArcadeRomType b)
{
	unsigned ai = static_cast<unsigned>(a);
	unsigned bi = static_cast<unsigned>(b);
	ai |= bi;
	return a = static_cast<ArcadeRomType>(ai);
}

MameNames::MameNames()
{
	std::string xmlpath;

	pugi::xml_document doc;
	pugi::xml_parse_result result;

	// Read mame games information
	xmlpath = ResourceManager::getInstance()->getResourcePath(":/arcaderoms.xml");
	if (Utils::FileSystem::exists(xmlpath))
	{
		result = doc.load_file(WINSTRINGW(xmlpath).c_str());
		if (result)
		{
			LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

			pugi::xml_node games = doc.child("roms");
			if (games)
			{
				std::string sTrue = "true";
				for (pugi::xml_node gameNode = games.child("rom"); gameNode; gameNode = gameNode.next_sibling("rom"))
				{
					if (!gameNode.attribute("id"))
						continue;

					std::string name = gameNode.attribute("id").value();

					ArcadeRom rom;

					if (gameNode.attribute("device") && gameNode.attribute("device").value() == sTrue)
					{
						rom.type |= ArcadeRomType::DEVICE;
						mArcadeRoms[name] = rom;
						continue;
					}

					if (gameNode.attribute("bios") && gameNode.attribute("bios").value() == sTrue)
					{
						rom.type |= ArcadeRomType::BIOS;
						mArcadeRoms[name] = rom;
						continue;
					}

					if (!gameNode.attribute("name"))
						continue;

					rom.displayName = gameNode.attribute("name").value();
					rom.cloneOf = gameNode.attribute("cloneof").value();

					if (gameNode.attribute("vert") && gameNode.attribute("vert").value() == sTrue)
						rom.type |= ArcadeRomType::VERTICAL;

					// if (gameNode.attribute("gun") && gameNode.attribute("gun").value() == sTrue)
					//	rom.type |= ArcadeRomType::LIGHTGUN;

					// if (gameNode.attribute("wheel") && gameNode.attribute("wheel").value() == sTrue)
					//	rom.type |= ArcadeRomType::WHEEL;

					// if (gameNode.attribute("trackball") && gameNode.attribute("trackball").value() == sTrue)
					//	rom.type |= ArcadeRomType::TRACKBALL;

					// if (gameNode.attribute("spinner") && gameNode.attribute("spinner").value() == sTrue)
					//	rom.type |= ArcadeRomType::SPINNER;

					mArcadeRoms[name] = rom;
				}
			}
			else
				LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\" <roms> root is missing !";
		}
		else
			LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << result.description();
	}

	// Read gun games for non arcade systems
	xmlpath = ResourceManager::getInstance()->getResourcePath(":/gamesdb.xml");
	if (Utils::FileSystem::exists(xmlpath))
	{
		result = doc.load_file(WINSTRINGW(xmlpath).c_str());
		if (result)
		{
			pugi::xml_node systems = doc.child("systems");
			if (systems)
			{
				LOG(LogInfo) << "Parsing XML file \"" << xmlpath;

				for (pugi::xml_node systemNode = systems.child("system"); systemNode; systemNode = systemNode.next_sibling("system"))
				{
					if (!systemNode.attribute("id"))
						continue;

					std::string systemNames = systemNode.attribute("id").value();
					for (const auto& systemName : Utils::String::split(systemNames, ','))
					{
						std::unordered_set<std::string> gunGames;
						std::unordered_set<std::string> wheelGames;
						std::unordered_set<std::string> trackballGames;
						std::unordered_set<std::string> spinnerGames;
						std::unordered_set<std::string> allGameIds;
						std::map<std::string, std::string> allGamesNames;

						for (pugi::xml_node gameNode = systemNode.child("game"); gameNode; gameNode = gameNode.next_sibling("game"))
						{
							if (!gameNode.attribute("id"))
								continue;

							std::string gameId = gameNode.attribute("id").value();
							std::string gameName = gameNode.attribute("name").value();
							if (gameId.empty() || gameId == "default")
								continue;

							allGameIds.insert(gameId);

							if (gameNode.child("gun"))
								gunGames.insert(gameId);

							if (gameNode.child("wheel"))
								wheelGames.insert(gameId);

							if (gameNode.child("trackball"))
								trackballGames.insert(gameId);

							if (gameNode.child("spinner"))
								spinnerGames.insert(gameId);

							allGamesNames[gameId] = gameName;
						}

						if (systemName != "arcade")
							mNonArcadeGames[Utils::String::trim(systemName)] = allGameIds;

						if (gunGames.size())
						{
							if (systemName == "arcade")
							{
								for (const auto& game : gunGames)
								{
									auto it = mArcadeRoms.find(game);
									if (it == mArcadeRoms.cend())
									{
										ArcadeRom rom;
										rom.type |= ArcadeRomType::LIGHTGUN;
										rom.displayName = allGamesNames[game];
										mArcadeRoms[game] = rom;
									}
									else
										it->second.type |= ArcadeRomType::LIGHTGUN;
								}
							}
							else
								mNonArcadeGunGames[Utils::String::trim(systemName)] = gunGames;
						}

						if (wheelGames.size())
						{
							if (systemName == "arcade")
							{
								for (const auto& game : wheelGames)
								{
									auto it = mArcadeRoms.find(game);
									if (it == mArcadeRoms.cend())
									{
										ArcadeRom rom;
										rom.type |= ArcadeRomType::WHEEL;
										rom.displayName = allGamesNames[game];
										mArcadeRoms[game] = rom;
									}
									else
										it->second.type |= ArcadeRomType::WHEEL;
								}
							}
							else
								mNonArcadeWheelGames[Utils::String::trim(systemName)] = wheelGames;
						}

						if (trackballGames.size())
						{
							if (systemName == "arcade")
							{
								for (const auto& game : trackballGames)
								{
									auto it = mArcadeRoms.find(game);
									if (it == mArcadeRoms.cend())
									{
										ArcadeRom rom;
										rom.type |= ArcadeRomType::TRACKBALL;
										rom.displayName = allGamesNames[game];
										mArcadeRoms[game] = rom;
									}
									else
										it->second.type |= ArcadeRomType::TRACKBALL;
								}
							}
							else
								mNonArcadeTrackballGames[Utils::String::trim(systemName)] = trackballGames;
						}

						if (spinnerGames.size())
						{
							if (systemName == "arcade")
							{
								for (const auto& game : spinnerGames)
								{
									auto it = mArcadeRoms.find(game);
									if (it == mArcadeRoms.cend())
									{
										ArcadeRom rom;
										rom.type |= ArcadeRomType::SPINNER;
										rom.displayName = allGamesNames[game];
										mArcadeRoms[game] = rom;
									}
									else
										it->second.type |= ArcadeRomType::SPINNER;
								}
							}
							else
								mNonArcadeSpinnerGames[Utils::String::trim(systemName)] = spinnerGames;
						}

						if (allGamesNames.size())
						{
							if (systemName == "arcade")
							{
								for (auto game = allGamesNames.begin(); game != allGamesNames.end(); game++)
								{
									auto it = mArcadeRoms.find(game->first);
									if (it == mArcadeRoms.cend())
									{
										// add as simple arcade rom
										ArcadeRom rom;
										rom.displayName = game->second;
										mArcadeRoms[game->first] = rom;
									}
								}
							}
						}
					}
				}
			}
			else
				LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\" <systems> root is missing !";
		}
		else
			LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << result.description();
	}

}   // MameNames

MameNames::~MameNames()
{

}   // ~MameNames
