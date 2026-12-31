#include "scrapers/SteamScraperHost.h"

#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct WantedLookupSink
	{
		SteamGridDBArtwork* artwork;
	};

	struct StoreLookupSink
	{
		SteamGridDBArtwork* artwork;
	};

	void addWantedLookup(void* out, size_t game, uint8_t picture, EsText reference) noexcept
	{
		auto* sink = static_cast<WantedLookupSink*>(out);
		sink->artwork->add(game, static_cast<SteamGridDB::Kind>(picture), text(reference));
	}

	void addStoreLookup(void* out, size_t game, uint8_t picture, EsSteamGridLookup lookup, EsText reference, EsText url) noexcept
	{
		auto* sink = static_cast<StoreLookupSink*>(out);
		const auto kind = static_cast<SteamGridDB::Kind>(picture);
		if (lookup == EsSteamGridLookup::Probe)
			sink->artwork->add(game, kind, text(reference), text(url));
		else
			sink->artwork->add(game, kind, text(reference));
	}

	void addGridGame(void* out, EsText reference, EsText name) noexcept
	{
		static_cast<std::vector<SteamGridDB::Game>*>(out)->push_back({ text(reference), text(name) });
	}

	void applyGridResult(void* out, const EsSteamGridResult* found) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		if (found->hasName)
			result.mdl.set(MetaDataId::Name, text(found->name));
		if (found->keptName.length > 0)
			result.keptName = text(found->keptName);
		for (size_t i = 0; i < found->mediaCount; ++i)
		{
			const EsSteamGridResultMedia& media = found->medias[i];
			result.urls[static_cast<MetaDataId>(media.id)] = ScraperSearchItem(text(media.url), text(media.format));
		}
	}
}   // namespace

EsSteamArtworkSettings SteamScraperHost::ArtworkSettings::view() const
{
	return { Utils::RustText::view(imageSource), Utils::RustText::view(thumbSource), Utils::RustText::view(logoSource), scrapeFanart };
}

SteamScraperHost::ArtworkSettings SteamScraperHost::readArtworkSettings()
{
	auto settings = Settings::getInstance();
	return {
		settings->getString("ScrapperImageSrc"),
		settings->getString("ScrapperThumbSrc"),
		settings->getString("ScrapperLogoSrc"),
		settings->getBool("ScrapeFanart"),
	};
}

void SteamScraperHost::loadGridGames(const std::string& response, const std::string& appReference, const std::string& title, bool isManual, std::vector<SteamGridDB::Game>& games)
{
	games.clear();
	es_steam_grid_games(view(response), view(appReference), view(title), isManual, &games, addGridGame);
}

void SteamScraperHost::requestWantedLookups(SteamGridDBArtwork& artwork, const std::vector<SteamGridDB::Game>& games)
{
	const ArtworkSettings settings = readArtworkSettings();
	const EsSteamArtworkSettings choices = settings.view();
	std::vector<EsText> references;
	references.reserve(games.size());
	for (const auto& game : games)
		references.push_back(view(game.reference));
	WantedLookupSink sink{ &artwork };
	es_steam_grid_wanted_lookups({ references.data(), references.size() }, &choices, &sink, addWantedLookup);
}

void SteamScraperHost::requestStoreLookups(SteamGridDBArtwork& artwork, const std::vector<SteamStore::Game>& games)
{
	const ArtworkSettings settings = readArtworkSettings();
	const EsSteamArtworkSettings choices = settings.view();
	const bool preferred = Settings::getInstance()->getBool("SteamGridDBPreferred");

	std::vector<uint32_t> ids;
	std::vector<EsSteamArtwork> artworks;
	ids.reserve(games.size());
	artworks.reserve(games.size());
	for (const SteamStore::Game& game : games)
	{
		ids.push_back(game.appId);
		artworks.push_back({ view(""), view(game.box), view(game.logo), view(game.fanart) });
	}

	StoreLookupSink sink{ &artwork };
	es_steam_grid_store_lookups({ ids.data(), ids.size() }, artworks.data(), artworks.size(), &choices, preferred, &sink, addStoreLookup);
}

void SteamScraperHost::addGridResults(const SteamGridDBArtwork& artwork, const std::vector<SteamGridDB::Game>& games, FileData* game, std::vector<ScraperSearchResult>& results)
{
	const std::string currentName = game->getMetadata(MetaDataId::Name);
	const std::string stem = Utils::FileSystem::getStem(game->getPath());
	const ArtworkSettings settings = readArtworkSettings();
	const EsSteamArtworkSettings choices = settings.view();

	for (size_t i = 0; i < games.size(); ++i)
	{
		SteamScraperCommon::Artwork images;
		artwork.apply(i, SteamGridDB::Kind::Box, images.box);
		artwork.apply(i, SteamGridDB::Kind::Logo, images.logo);
		artwork.apply(i, SteamGridDB::Kind::FanArt, images.fanart);

		const EsSteamArtwork values = { view(""), view(images.box), view(images.logo), view(images.fanart) };
		// starts from the current metadata, so accepting the result keeps every text
		ScraperSearchResult result("SteamGridDB");
		result.mdl = game->getMetadata();
		if (es_steam_grid_result(view(games[i].name), view(currentName), view(stem), &values, &choices, &result, applyGridResult))
			results.push_back(result);
	}
}

void SteamScraperHost::addSteamResults(SteamGridDBArtwork& artwork, std::vector<SteamStore::Game>& games, std::vector<ScraperSearchResult>& results)
{
	for (size_t i = 0; i < games.size(); ++i)
	{
		SteamStore::Game& game = games[i];
		artwork.apply(i, SteamGridDB::Kind::Box, game.box);
		artwork.apply(i, SteamGridDB::Kind::Logo, game.logo);
		artwork.apply(i, SteamGridDB::Kind::FanArt, game.fanart);
		results.push_back(steamResult(game));
	}
}
