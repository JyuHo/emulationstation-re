// Picture requests of SteamGridDB, used by its own scraper and to complete the Steam one.
#include "scrapers/SteamGridDBArtwork.h"

#include "Log.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

bool SteamGridDBArtwork::isAvailable()
{
	return es_steam_grid_available(view(Settings::getInstance()->getString("SteamGridDBAPIKey")));
}

// The rules of the pictures (which kinds are wanted, the headers and the steps of a check) are
// in Rust: rust/es-utils/src/steam_grid.rs. This file only sends the requests and keeps the
// lookups, so that the scraper of Steam can share them.
bool SteamGridDBArtwork::isWanted(SteamGridDB::Kind kind)
{
	auto settings = Settings::getInstance();
	const std::string imageSource = settings->getString("ScrapperImageSrc");
	const std::string thumbSource = settings->getString("ScrapperThumbSrc");
	const std::string logoSource = settings->getString("ScrapperLogoSrc");
	return es_steam_grid_wanted(static_cast<uint8_t>(kind), view(imageSource), view(thumbSource), view(logoSource), settings->getBool("ScrapeFanart"));
}

HttpReqOptions SteamGridDBArtwork::requestOptions()
{
	const EsSteamGridRequestOptions rules = es_steam_grid_request_options(false);
	HttpReqOptions options;
	options.verifySsl = rules.verifySsl;   // the key is in the header
	options.acceptCompressed = rules.acceptCompressed;
	options.quietErrors = rules.quietErrors;   // a game without pictures is answered with a 404
	std::string authorization;
	es_steam_grid_authorization(view(Settings::getInstance()->getString("SteamGridDBAPIKey")), &authorization, append);
	options.customHeaders.push_back(authorization);
	return options;
}

void SteamGridDBArtwork::add(size_t game, SteamGridDB::Kind kind, const std::string& reference, const std::string& currentUrl)
{
	Lookup lookup;
	lookup.game = game;
	lookup.kind = kind;
	lookup.reference = reference;

	if (currentUrl.empty())
		ask(lookup);
	else
	{
		const EsSteamGridRequestOptions rules = es_steam_grid_request_options(true);
		HttpReqOptions options;
		options.verifySsl = rules.verifySsl;
		options.acceptCompressed = rules.acceptCompressed;
		options.quietErrors = rules.quietErrors;
		lookup.probe = std::make_unique<HttpReq>(currentUrl, &options);
	}

	mLookups.push_back(std::move(lookup));
}

void SteamGridDBArtwork::ask(Lookup& lookup)
{
	HttpReqOptions options = requestOptions();
	std::string url;
	es_steam_grid_images_url(static_cast<uint8_t>(lookup.kind), view(lookup.reference), &url, append);
	lookup.request = std::make_unique<HttpReq>(url, &options);
}

void SteamGridDBArtwork::update(Lookup& lookup)
{
	if (lookup.probe != nullptr)
	{
		const HttpReq::Status status = lookup.probe->status();
		switch (es_steam_grid_probe_step(status))
		{
		case EsSteamGridProbeStep::Wait:
			return;
		case EsSteamGridProbeStep::Accepted:
			lookup.probe.reset();
			lookup.done = true;
			return;
		case EsSteamGridProbeStep::Ask:
			lookup.probe.reset();
			ask(lookup);
			return;
		}
	}

	const HttpReq::Status status = lookup.request->status();
	switch (es_steam_grid_image_step(status))
	{
	case EsSteamGridImageStep::Wait:
		return;
	case EsSteamGridImageStep::Found:
		lookup.url = SteamGridDB::parseImage(lookup.request->getContent(), lookup.kind);
		break;
	case EsSteamGridImageStep::Missing:
		break;
	case EsSteamGridImageStep::Failed:
		LOG(LogWarning) << "SteamGridDB: no picture for " << lookup.reference << ", status " << status;
		break;
	}

	lookup.request.reset();
	lookup.done = true;
}

bool SteamGridDBArtwork::update()
{
	bool done = true;
	for (auto& lookup : mLookups)
	{
		if (!lookup.done)
			update(lookup);

		done = done && lookup.done;
	}

	return done;
}

void SteamGridDBArtwork::apply(size_t game, SteamGridDB::Kind kind, std::string& url) const
{
	for (const auto& lookup : mLookups)
		if (lookup.game == game && lookup.kind == kind && !lookup.url.empty())
			url = lookup.url;
}
