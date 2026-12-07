// Media path resolution of the gamelist cleanup: a missing metadata path is looked up in the
// conventional folders (-image, -thumb, -marquee...), then removed from the node when no file
// matches. The resolved path is stored relative to the system start path.
#include "Gamelist.h"
#include "GamelistInternal.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

bool resolveMissingMedia(pugi::xml_node fileNode, pugi::xml_node mddPath, const MetaDataDecl& mdd,
    FileData* file, SystemData* system, const std::string& gamePath, std::set<std::string>& knownMedias)
{
	std::string ext = ".jpg";
	std::string folder = "/images/";
	std::string suffix;

	switch (mdd.id)
	{
	case MetaDataId::Image:
		suffix = "image";
		break;
	case MetaDataId::Thumbnail:
		suffix = "thumb";
		break;
	case MetaDataId::Marquee:
		suffix = "marquee";
		break;
	case MetaDataId::Video:
		suffix = "video";
		folder = "/videos/";
		ext = ".mp4";
		break;
	case MetaDataId::FanArt:
		suffix = "fanart";
		break;
	case MetaDataId::BoxBack:
		suffix = "boxback";
		break;
	case MetaDataId::BoxArt:
		suffix = "box";
		break;
	case MetaDataId::Wheel:
		suffix = "wheel";
		break;
	case MetaDataId::TitleShot:
		suffix = "titleshot";
		break;
	case MetaDataId::Manual:
		suffix = "manual";
		folder = "/manuals/";
		ext = ".pdf";
		break;
	case MetaDataId::Magazine:
		suffix = "magazine";
		folder = "/magazines/";
		ext = ".pdf";
		break;
	case MetaDataId::Map:
		suffix = "map";
		break;
	case MetaDataId::Cartridge:
		suffix = "cartridge";
		break;
	default:
		break;
	}

	if (!suffix.empty())
	{
		std::string mediaPath = system->getStartPath() + folder + file->getDisplayName() + "-" + suffix + ext;

		if (ext == ".pdf" && !Utils::FileSystem::exists(mediaPath))
		{
			mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".pdf";
			if (!Utils::FileSystem::exists(mediaPath))
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".cbz";
		}
		else if (ext != ".jpg" && !Utils::FileSystem::exists(mediaPath))
			mediaPath = system->getStartPath() + folder + file->getDisplayName() + ext;
		else if (ext == ".jpg" && !Utils::FileSystem::exists(mediaPath))
			mediaPath = system->getStartPath() + folder + file->getDisplayName() + "-" + suffix + ".png";

		if (mdd.id == MetaDataId::Image && !Utils::FileSystem::exists(mediaPath))
			mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".jpg";
		if (mdd.id == MetaDataId::Image && !Utils::FileSystem::exists(mediaPath))
			mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".png";

		if (Utils::FileSystem::exists(mediaPath))
		{
			auto relativePath = Utils::FileSystem::createRelativePath(mediaPath, system->getStartPath(), true);

			fileNode.append_child(mdd.key.c_str()).text().set(relativePath.c_str());

			LOG(LogInfo) << "CleanupGamelist : Add resolved " << mdd.key << " path " << mediaPath << " to game " << gamePath << " in system " << system->getName();
			knownMedias.insert(mediaPath);
			return true;
		}
	}

	if (mddPath)
	{
		LOG(LogInfo) << "CleanupGamelist : Remove " << mdd.key << " path to game " << gamePath << " in system " << system->getName();
		fileNode.remove_child(mdd.key.c_str());
		return true;
	}

	return false;
}
