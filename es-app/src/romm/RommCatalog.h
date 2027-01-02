#pragma once
#ifndef ES_APP_ROMM_ROMM_CATALOG_H
#define ES_APP_ROMM_ROMM_CATALOG_H

#include <string>
#include <unordered_map>

namespace Utils
{
	namespace Xml
	{
		class Node;
	}
}   // namespace Utils
class SystemData;
class FileData;

namespace Romm
{
	// Where the games of the server are kept, one file by system
	std::string getLibraryDir(const std::string& baseUrl);

	// The bytes of a game that is not on this device, or 0
	long long getRemoteSize(const std::string& path);

	// The games of the server in the lists of ES: the rules are in Rust (rust/es-utils/src/romm_catalog_state.rs and
	// romm_catalog_inject.rs). A game is known by its path in ES.
	class RommCatalog
	{
	  public:
		// Before the systems are made, in one thread: reads the settings and what is kept of the library
		static void prepare(const Utils::Xml::Node& systemList);

		static bool isActive();
		static bool hasGamesFor(const std::string& systemName);

		// When a system is made: several threads do it. The files of this device win. afterGamelist: gamelist.xml was read,
		// and it is the only source of the games (ParseGamelistOnly)
		static void inject(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, bool afterGamelist);

		// The number of a game on the server, even if it is already on this device, or 0
		static int getRomId(const std::string& path);

		// Even if ES does not show the system
		static std::string getSystemFullName(const std::string& systemName);
	};
}   // namespace Romm

#endif
