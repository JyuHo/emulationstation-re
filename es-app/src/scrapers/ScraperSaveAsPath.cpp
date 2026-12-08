#include "scrapers/Scraper.h"

#include "FileData.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"

// Builds the destination path for one scraped asset. Images, videos and
// manuals live in their own sub-folder and share a suffix naming scheme.
std::string Scraper::getSaveAsPath(FileData* game, const MetaDataId metadataId, const std::string& extension)
{
	std::string suffix = "image";
	std::string folder = "images";

	// The suffix keeps several assets of the same game from colliding; videos
	// and manuals also get a dedicated folder.
	switch (metadataId)
	{
	case MetaDataId::Thumbnail:
		suffix = "thumb";
		break;
	case MetaDataId::Marquee:
		suffix = "marquee";
		break;
	case MetaDataId::Video:
		suffix = "video";
		folder = "videos";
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
		folder = "manuals";
		break;
	case MetaDataId::Magazine:
		suffix = "magazine";
		folder = "magazines";
		break;
	case MetaDataId::Map:
		suffix = "map";
		break;
	case MetaDataId::Cartridge:
		suffix = "cartridge";
		break;
	case MetaDataId::Bezel:
		suffix = "bezel";
		break;
	default:
		break;
	}

	auto system = game->getSourceFileData()->getSystem();

	const std::string name = Utils::FileSystem::getStem(game->getPath()) + "-" + suffix;

	std::string path = system->getRootFolder()->getPath() + "/" + folder + "/";

	if (!Utils::FileSystem::exists(path))
		Utils::FileSystem::createDirectory(path);

	path += name + extension;
	return path;
}
