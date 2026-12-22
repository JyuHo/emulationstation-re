// Picture requests of SteamGridDB, used by its own scraper and to complete the Steam one.
#include "scrapers/SteamGridDBArtwork.h"

#include "Log.h"
#include "Settings.h"

const std::string SteamGridDBArtwork::API_URL = "https://www.steamgriddb.com/api/v2/";

namespace
{
	std::string apiKey()
	{
		return SteamGridDB::cleanKey(Settings::getInstance()->getString("SteamGridDBAPIKey"));
	}
}   // namespace

bool SteamGridDBArtwork::isAvailable()
{
	return !apiKey().empty();
}

bool SteamGridDBArtwork::isWanted(SteamGridDB::Kind kind)
{
	auto settings = Settings::getInstance();
	const std::string imageSource = settings->getString("ScrapperImageSrc");

	if (kind == SteamGridDB::Kind::Box)
		return imageSource == "box-2D" || settings->getString("ScrapperThumbSrc") == "box-2D";

	if (kind == SteamGridDB::Kind::Logo)
		return !settings->getString("ScrapperLogoSrc").empty();

	return imageSource == "fanart" || settings->getBool("ScrapeFanart");
}

HttpReqOptions SteamGridDBArtwork::requestOptions()
{
	HttpReqOptions options;
	options.verifySsl = true;   // the key is in the header
	options.acceptCompressed = true;
	options.quietErrors = true;   // a game without pictures is answered with a 404
	options.customHeaders.push_back("Authorization: Bearer " + apiKey());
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
		HttpReqOptions options;
		options.verifySsl = true;
		options.quietErrors = true;
		lookup.probe = std::make_unique<HttpReq>(currentUrl, &options);
	}

	mLookups.push_back(std::move(lookup));
}

void SteamGridDBArtwork::ask(Lookup& lookup)
{
	HttpReqOptions options = requestOptions();
	lookup.request = std::make_unique<HttpReq>(API_URL + SteamGridDB::imagesPath(lookup.kind, lookup.reference), &options);
}

void SteamGridDBArtwork::update(Lookup& lookup)
{
	if (lookup.probe != nullptr)
	{
		const HttpReq::Status status = lookup.probe->status();
		if (status == HttpReq::REQ_IN_PROGRESS)
			return;

		lookup.probe.reset();
		if (status == HttpReq::REQ_SUCCESS)
			lookup.done = true;
		else
			ask(lookup);

		return;
	}

	const HttpReq::Status status = lookup.request->status();
	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	if (status == HttpReq::REQ_SUCCESS)
		lookup.url = SteamGridDB::parseImage(lookup.request->getContent(), lookup.kind);
	else if (status != HttpReq::REQ_404_NOTFOUND)
		LOG(LogWarning) << "SteamGridDB: no picture for " << lookup.reference << ", status " << status;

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
