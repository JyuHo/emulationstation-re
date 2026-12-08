// Media lookup of the HfsDB scraper: a scrape source names a list of media tags with a fallback
// order, and applyMediaUrls fills the result URLs with the first match of each enabled category.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"

#include "Settings.h"
#include "utils/FileSystemUtil.h"

#include <set>
#include <string>
#include <vector>

using namespace rapidjson;

namespace HfsDBDetail
{
	namespace
	{
		std::vector<std::string> getMediaTagNames(std::string imageSource)
		{
			if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
				return { "screenshot/in game", "screenshot/title", "screenshot" };

			if (imageSource == "sstitle")
				return { "screenshot/title", "screenshot/in game", "screenshot" };

			if (imageSource == "box-2D")
				return { "cover2d/front", "cover2d", "artwork/Flyer", "cover3d" };

			if (imageSource == "box-3D")
				return { "cover3d", "cover2d/front" };

			if (imageSource == "wheel" || imageSource == "wheel-hd")
				return { "logo" };

			if (imageSource == "marquee")
				return { "wheel", "artwork/Marquee" };

			if (imageSource == "video")
				return { "video" };

			if (imageSource == "manual")
				return { "manual" };

			if (imageSource == "fanart")
				return { "wallpaper", "artwork" };

			if (imageSource == "box-2D-back")
				return { "cover2d/back" };

			return std::vector<std::string>();
		}
	}   // namespace

	// A source such as "box-2D" is tried with its most specific tag first, then the broader ones, and
	// the first media that carries the requested subtype wins. An unknown source finds nothing.
	std::string findMedia(const rapidjson::Value& game, const std::string& scrapeSource)
	{
		if (!game.HasMember("medias") || !game["medias"].IsArray())
			return "";

		std::set<std::string> tags;
		for (auto tag : getMediaTagNames(scrapeSource))
		{
			std::string tagName = tag;
			std::string tagType;

			auto idx = tagName.find("/");
			if (idx != std::string::npos)
			{
				tagType = tagName.substr(idx + 1);
				tagName = tagName.substr(0, idx);
			}

			const Value& medias = game["medias"];
			for (int i = 0; i < (int)medias.Size(); ++i)
			{
				auto& media = medias[i];
				if (!media.HasMember("type") || !media["type"].IsString() || !media.HasMember("file") || !media["file"].IsString())
					continue;

				if (tagName != media["type"].GetString())
					continue;

				if (!tagType.empty())
				{
					if (media.HasMember("metadata") && media["metadata"].IsArray())
					{
						const Value& metadatas = media["metadata"];
						for (int i = 0; i < (int)metadatas.Size(); ++i)
						{
							auto& metadata = metadatas[i];

							if (!metadata.HasMember("name") || !metadata["name"].IsString() || !metadata.HasMember("value") || !metadata["value"].IsString())
								continue;

							std::string name = metadata["name"].GetString();
							std::string value = metadata["value"].GetString();
							if ((name == tagName + "type") && value == tagType)
								return media["file"].GetString();
						}
					}

					if (media.HasMember("description") && media["description"].IsString())
					{
						auto desc = media["description"].GetString();
						if (desc == tagType)
							return media["file"].GetString();
					}

					continue;
				}

				return media["file"].GetString();
			}
		}

		return "";
	}

	void applyMediaUrls(const rapidjson::Value& game, ScraperSearchResult& result)
	{
		// Process medias

		auto art = findMedia(game, Settings::getInstance()->getString("ScrapperImageSrc"));
		if (!art.empty())
			result.urls[MetaDataId::Image] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));

		if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		{
			auto art = findMedia(game, Settings::getInstance()->getString("ScrapperThumbSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Thumbnail] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		{
			auto art = findMedia(game, Settings::getInstance()->getString("ScrapperLogoSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Marquee] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		{
			auto art = findMedia(game, "sstitle");
			if (!art.empty())
				result.urls[MetaDataId::TitleShot] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeVideos"))
		{
			auto art = findMedia(game, "video");
			if (!art.empty())
				result.urls[MetaDataId::Video] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeManual"))
		{
			auto art = findMedia(game, "manual");
			if (!art.empty())
				result.urls[MetaDataId::Manual] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeFanart"))
		{
			auto art = findMedia(game, "fanart");
			if (!art.empty())
				result.urls[MetaDataId::FanArt] = ScraperSearchItem(art, Utils::FileSystem::getExtension(art));
		}

		if (Settings::getInstance()->getBool("ScrapeBoxBack"))
		{
			auto art = findMedia(game, "box-2D-back");
			if (!art.empty())
				result.urls[MetaDataId::BoxBack] = ScraperSearchItem(art);
		}
	}
}   // namespace HfsDBDetail

#endif
