#pragma once
#ifndef ES_APP_ROMM_ROMM_CATALOG_H
#define ES_APP_ROMM_ROMM_CATALOG_H

#include "romm/RommMedia.h"

#include <string>
#include <unordered_map>
#include <vector>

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
	// What the downloader needs for a remote game, looked up by its ES path.
	struct RemoteGame
	{
		int romId = 0;
		int fileId = 0;
		long long size = 0;
		std::string fileName;
		std::string mediaUrl[(size_t)Media::Count];
		std::string mediaFile[(size_t)Media::Count];

		// Multi-file games ("" = one file, fileId). The ES entry is fileName in the system folder:
		//   "m3u"    : <name>.m3u, its files in the <name>/ folder beside it (ES hides the discs a
		//              playlist lists, and the folder once empty); discs = the playlist, in order
		//   "folder" : <name>.<ext>/ is the game (systems whose games are folders: dos .pc, ps3 .ps3...)
		//   "loose"  : a .m3u RomM lists as a game of its own, beside the games it lists (the discs);
		//              parts = those games' files (romId), discs = the playlist lines
		struct Part
		{
			int id = 0;
			std::string path;
			long long size = 0;
			int romId = 0;
		};   // path relative to the game folder; romId 0: this game
		std::string kind;
		std::string folderName;
		std::vector<Part> parts;
		std::vector<std::string> discs;
	};

// Snapshot files: <server cache>/library/<system>.xml
std::string getLibraryDir(const std::string& baseUrl);

class RommCatalog
{
  public:
	// SystemData::loadConfig, single threaded, before any system is built.
	// Reads the configuration and indexes the snapshot. Does nothing when RomM is disabled.
	static void prepare(const Utils::Xml::Node& systemList);

	static bool isActive();
	static bool hasGamesFor(const std::string& systemName);

	// SystemData constructor (systems are built in parallel threads).
	// afterGamelist = false : called right after the disk scan (normal mode); local files win.
	// afterGamelist = true  : called after gamelist.xml parsing (ParseGamelistOnly mode).
	static void inject(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, bool afterGamelist);

	static bool getRemoteGame(const std::string& path, RemoteGame& game);

	// Any RomM game ES shows (not downloaded yet, or already on the device)
	static bool getKnownGame(const std::string& path, RemoteGame& game);

	// A RomM game whose files were deleted from the device: offered for download again
	static void registerRemote(const std::string& path, const RemoteGame& game);

	// RomM id of a game ES shows (not downloaded yet, or already on the device), 0 otherwise
	static int getRomId(const std::string& path);

	// Full name from es_systems (the system may not be loaded)
	static std::string getSystemFullName(const std::string& systemName);

	// Server URL of the indexed catalog, without trailing slash
	static std::string getBaseUrl();
};

}   // namespace Romm

#endif
