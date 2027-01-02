#pragma once

// The rules that the scrapers of v4.0.0 asked to Rust and that es-ffi does not have any more. They are included before
// each file of this folder, so that those stay as they were

#include "MetaData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>

// The pages of ES have the class of today, whose destructor is in their files too
#define ScraperSearchHandle V4SearchHandle

namespace V4Rules
{
	struct Source
	{
		const char* name;
		size_t index;
	};

	// The address of a source in the medias of a game, or nothing
	inline EsText media(const EsText* medias, size_t count, std::initializer_list<Source> sources, const std::string& wanted)
	{
		for (const Source& source : sources)
			if (wanted == source.name)
				return source.index < count ? medias[source.index] : EsText{};
		return {};
	}

	// "add" gets the picture, the thumbnail and the logo that the settings ask for
	template <typename Settings, typename Add>
	void addPictures(const Settings& settings, const Add& add)
	{
		using Utils::RustText::text;
		const std::string image = text(settings.imageSource);
		const std::string thumb = text(settings.thumbSource);
		const std::string logo = text(settings.logoSource);
		add(MetaDataId::Image, image);
		if (!thumb.empty() && thumb != image)
			add(MetaDataId::Thumbnail, thumb);
		if (!logo.empty())
			add(MetaDataId::Marquee, logo);
	}
}   // namespace V4Rules

inline void es_games_db_result_media(const EsGamesDbMedia* medias, size_t count, const EsGamesDbMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url))
{
	const auto addMedia = [&](MetaDataId id, const std::string& source)
	{
		std::string kind = source;
		if (source == "ss" || source == "mixrbv2" || source == "mixrbv1" || source == "mixrbv")
			kind = "screenshot";
		else if (source == "sstitle")
			kind = "titlescreen";
		else if (source == "box-2D" || source == "box-3D")
			kind = "boxart";
		else if (source == "wheel" || source == "marquee" || source == "wheel-hd")
			kind = "clearlogo";
		for (size_t i = 0; i < count; ++i)
			if (Utils::RustText::text(medias[i].kind) == kind)
			{
				if (medias[i].url.length > 0)
					add(out, static_cast<uint8_t>(id), medias[i].url);
				return;
			}
	};
	V4Rules::addPictures(*settings, addMedia);
	if (settings->scrapeTitleShot)
		addMedia(MetaDataId::TitleShot, "sstitle");
	if (settings->scrapeFanart)
		addMedia(MetaDataId::FanArt, "fanart");
	if (settings->scrapeBoxBack)
		addMedia(MetaDataId::BoxBack, "box-2D-back");
}

inline void es_hfs_db_result_media(const EsText* medias, size_t count, const EsHfsDbMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format))
{
	const auto addMedia = [&](MetaDataId id, const std::string& source, bool hasFormat)
	{
		const EsText url = V4Rules::media(medias, count, { { "ss", 0 }, { "mixrbv", 0 }, { "mixrbv1", 0 }, { "mixrbv2", 0 }, { "sstitle", 1 }, { "box-2D", 2 }, { "box-3D", 3 }, { "wheel", 4 }, { "wheel-hd", 4 }, { "marquee", 5 }, { "video", 6 }, { "manual", 7 }, { "fanart", 8 }, { "box-2D-back", 9 } }, source);
		if (url.length == 0)
			return;
		const std::string format = hasFormat ? Utils::FileSystem::getExtension(Utils::RustText::text(url)) : "";
		add(out, static_cast<uint8_t>(id), url, Utils::RustText::view(format));
	};
	V4Rules::addPictures(*settings, [&](MetaDataId id, const std::string& source)
	    { addMedia(id, source, true); });
	if (settings->scrapeTitleShot)
		addMedia(MetaDataId::TitleShot, "sstitle", true);
	if (settings->scrapeVideos)
		addMedia(MetaDataId::Video, "video", false);
	if (settings->scrapeManual)
		addMedia(MetaDataId::Manual, "manual", false);
	if (settings->scrapeFanart)
		addMedia(MetaDataId::FanArt, "fanart", true);
	if (settings->scrapeBoxBack)
		addMedia(MetaDataId::BoxBack, "box-2D-back", false);
}

inline void es_arcade_db_result_media(const EsText* medias, size_t count, const EsArcadeDbMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format))
{
	const auto addMedia = [&](MetaDataId id, const std::string& source, const std::string& format)
	{
		const EsText url = V4Rules::media(medias, count, { { "ss", 0 }, { "mixrbv", 0 }, { "mixrbv1", 0 }, { "mixrbv2", 0 }, { "sstitle", 1 }, { "box-2D", 2 }, { "box-3D", 2 }, { "wheel", 3 }, { "wheel-hd", 3 }, { "marquee", 3 }, { "video", 4 } }, source);
		if (url.length > 0)
			add(out, static_cast<uint8_t>(id), url, Utils::RustText::view(format));
	};
	V4Rules::addPictures(*settings, [&](MetaDataId id, const std::string& source)
	    { addMedia(id, source, ".png"); });
	if (settings->scrapeTitleShot)
		addMedia(MetaDataId::TitleShot, "sstitle", ".png");
	if (settings->scrapeVideos)
		addMedia(MetaDataId::Video, "video", "");
}

// It had no choice of the first game alone
inline void es_hfs_db_games(EsText json, EsText language, void* out, EsAddHfsDbGame add)
{
	es_hfs_db_games(json, language, false, out, add);
}

// The genres of ES came after
inline void es_steam_result_fields(const EsSteamGame* game, bool scrapeRatings, void* out, void (*add)(void* out, uint8_t id, EsText value))
{
	es_steam_result_fields(game, scrapeRatings, nullptr, out, add);
}

// The extension of the files of a type, or nothing
inline EsText es_scraper_extension(EsText contentType)
{
	static const std::pair<std::string, std::string> EXTENSIONS[] = {
		{ "image/avif", ".avif" },
		{ "image/bmp", ".bmp" },
		{ "image/gif", ".gif" },
		{ "image/jpeg", ".jpg" },
		{ "image/jpg", ".jpg" },
		{ "image/png", ".png" },
		{ "image/svg+xml", ".svg" },
		{ "image/webp", ".webp" },
		{ "video/mp4", ".mp4" },
		{ "video/quicktime", ".mov" },
		{ "video/webm", ".webm" },
		{ "video/x-matroska", ".mkv" },
		{ "video/x-msvideo", ".avi" },
	};
	const std::string type = Utils::RustText::text(contentType);
	const std::string name = Utils::String::toLower(Utils::String::trim(type.substr(0, type.find(';'))));
	for (const auto& [other, extension] : EXTENSIONS)
		if (name == other)
			return Utils::RustText::view(extension);
	return {};
}
