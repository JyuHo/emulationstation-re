// The C++ code of the scraper of ScreenScraper that es-utils/src/screen_scraper.rs replaced: the reading of the answers.
#include "reference/ScreenScraper.h"

#include "reference/Genres.h"
#include "utils/StringUtil.h"
#include "utils/Uri.h"
#include "utils/XmlDocument.h"

#include <algorithm>

static bool fast = false;

static Utils::Xml::Node findMedia(const Utils::Xml::Node& media_list, const std::string& mediaName, const std::string& language, const std::string& region);

Utils::Xml::Node findChildByAttributeList(const Utils::Xml::Node& parent, const std::string& nodeName,
    const std::string& attributeName, const std::vector<std::string>& attributeValues)
{
	const auto nodes = parent.children(nodeName);
	for (const auto& value : attributeValues)
		for (const auto& node : nodes)
			if (node.attribute(attributeName) == value)
				return node;

	return {};
}

static std::string ensureUrl(const std::string& url)
{
	std::string ret = Utils::String::replace(
	    Utils::String::replace(url, " ", "%20"),
	    "#screenscraperserveur#", "https://www.screenscraper.fr/");

	if (fast)
	{
		Utils::Uri uri(url);

		auto gameid = uri.argument("jeuid");
		auto systemeid = uri.argument("systemeid");
		auto media = uri.argument("media");

		if (!gameid.empty() && !systemeid.empty() && !media.empty())
		{
			auto region = Utils::String::extractString(media, "(", ")", true);
			media = Utils::String::replace(media, region, "");
			region = Utils::String::extractString(region, "(", ")", false);

			if (media == "video" || media == "video-normalized")
				ret = "https://www.screenscraper.fr/medias/" + systemeid + "/" + gameid + "/" + media + ".mp4";
			else if (media != "manuel" && media != "map")
				ret = "https://www.screenscraper.fr/image.php?gameid=" + gameid + "&media=" + media + "&hd=0&region=" + region + "&num=&version=&maxwidth=1920&maxheight=1080";
		}
	}

	return ret;
}

static Utils::Xml::Node findMedia(const Utils::Xml::Node& media_list, const std::vector<std::string>& mediaNames, const std::string& language, const std::string& region)
{
	for (const std::string& media : mediaNames)
		if (auto art = findMedia(media_list, media, language, region))
			return art;

	return {};
}

static Utils::Xml::Node findMedia(const Utils::Xml::Node& media_list, const std::string& mediaName, const std::string& language, const std::string& region)
{
	// The media have the form <media type="..." region="..." format="...">
	auto results = media_list.children("media");
	std::erase_if(results, [&mediaName](const auto& media)
	    { return !media.hasAttribute("type") || media.attribute("type") != mediaName; });

	// Region fallback: WOR(LD), US, CUS(TOM?), JP, EU
	for (const auto& _region : std::vector<std::string>{ language, region, "wor", "us", "eu", "jp", "ss", "cus", "" })
		for (const auto& node : results)
			if (node.attribute("region") == _region)
				return node;

	return {};
}

static std::vector<std::string> getRipList(const std::string& imageSource)
{
	if (imageSource == "ss")
		return { "ss", "sstitle" };
	if (imageSource == "sstitle")
		return { "sstitle", "ss" };
	if (imageSource == "mixrbv1" || imageSource == "mixrbv")
		return { "mixrbv1", "mixrbv2" };
	if (imageSource == "mixrbv2")
		return { "mixrbv2", "mixrbv1" };
	if (imageSource == "box-2D")
		return { "box-2D", "box-3D" };
	if (imageSource == "box-3D")
		return { "box-3D", "box-2D" };
	if (imageSource == "wheel")
		return { "wheel", "wheel-hd", "wheel-steel", "wheel-carbon", "screenmarqueesmall", "screenmarquee" };
	if (imageSource == "wheel-hd")
		return { "wheel-hd", "wheel", "wheel-steel", "wheel-carbon", "screenmarqueesmall", "screenmarquee" };
	if (imageSource == "marquee")
		return { "screenmarqueesmall", "screenmarquee", "wheel", "wheel-hd", "wheel-steel", "wheel-carbon" };
	if (imageSource == "video")
		return { "video-normalized", "video" };

	// if (imageSource == "box-2D-back")
	//	return{ "box-2D-back" };

	return { imageSource };
}

static void addMedia(OldGame& result, const Utils::Xml::Node& media_list, size_t id, const std::string& source,
    const std::string& language, const std::string& region)
{
	auto ripList = getRipList(source);
	if (ripList.empty())
		return;

	Utils::Xml::Node art = findMedia(media_list, ripList, language, region);
	if (!art)
		return;

	result.urls[id] = { ensureUrl(art.text()), art.hasAttribute("format") ? "." + art.attribute("format") : "" };
}

static void processGenres(const Utils::Xml::Node& game, const std::string& language, OldGame& result)
{
	if (game.child("genres"))
	{
		bool adultGame = false;

		std::set<std::string> genreIds;

		std::string genre;
		std::string subgenre;

		for (const auto& node : game.child("genres").children("genre"))
		{
			if (node.attribute("langue") == "en")
			{
				std::string name = node.text();
				auto typeGenre = Reference::Genres::fromGenreName(name);
				if (typeGenre != nullptr)
				{
					adultGame |= (typeGenre->id == 413);

					if (typeGenre->parentId != 0)
						genreIds.erase(std::to_string(typeGenre->parentId));

					bool childexists = std::find_if(typeGenre->children.cbegin(), typeGenre->children.cend(),
					                       [genreIds](Reference::GameGenre* ch)
					                       { return genreIds.find(std::to_string(ch->id)) != genreIds.cend(); }) != typeGenre->children.cend();

					if (!childexists)
						genreIds.insert(std::to_string(typeGenre->id));
				}
			}

			if (node.attribute("principale") == "1" && node.attribute("langue") == language)
				genre = node.text();

			if (node.attribute("principale") == "0" && node.attribute("langue") == language)
				subgenre = node.text();
		}

		if (language != "en")
		{
			for (const auto& node : game.child("genres").children("genre"))
			{
				if (genre.empty() && node.attribute("principale") == "1" && node.attribute("langue") == "en")
					genre = node.text();

				if (subgenre.empty() && node.attribute("principale") == "0" && node.attribute("langue") == "en")
					subgenre = node.text();
			}
		}

		auto sep = genre.find('/');
		if (sep != std::string::npos)
			genre = Utils::String::trim(genre.substr(0, sep));

		sep = subgenre.find('/');
		if (genre.empty() || sep != std::string::npos)
			genre = subgenre;
		else if (!genre.empty() && !subgenre.empty())
			genre = genre + " / " + subgenre;

		if (!genre.empty())
			result.set(Field::Genre, genre);

		if (genreIds.size() > 0)
		{
			std::vector<std::string> list;
			list.reserve(genreIds.size());
			for (const auto& id : genreIds)
				list.push_back(id);

			result.set(Field::GenreIds, Utils::String::join(list, ","));
		}

		if (adultGame)
			result.isForAdults = true;
	}
}

static void processFamilies(const Utils::Xml::Node& game, const std::string& language, OldGame& result)
{
	if (game.child("familles"))
	{
		std::string family;
		for (const auto& node : game.child("familles").children("famille"))
		{
			if (node.attribute("principale") == "1" && node.attribute("langue") == language)
			{
				family = node.text();
				break;
			}
		}

		if (family.empty())
		{
			for (const auto& node : game.child("familles").children("famille"))
			{
				if (node.attribute("principale") == "1" && node.attribute("langue") == "en")
				{
					family = node.text();
					break;
				}
			}
		}

		if (family.empty())
		{
			for (const auto& node : game.child("familles").children("famille"))
			{
				family = node.text();
				break;
			}
		}

		if (!family.empty())
			result.set(Field::Family, family);
	}
}

std::vector<OldGame> oldScreenScraperGames(const Utils::Xml::Document& xmldoc, const OldSearch& search)
{
	std::vector<OldGame> games;
	fast = search.fast;
	Utils::Xml::Node data = xmldoc.root().child("Data");
	if (data.child("jeux"))
		data = data.child("jeux");

	for (const auto& game : data.children("jeu"))
	{
		OldGame result;

		std::string region = "us";

		std::string romlang;

		// Detect ROM region
		if (!search.fileRegion.empty())
			region = search.fileRegion;

		std::string language = search.locale;
		if (language.empty())
			language = "en";
		else
		{
			auto shortNameDivider = language.find('_');
			if (shortNameDivider != std::string::npos)
			{
				if (search.fileRegion.empty())
					region = Utils::String::toLower(language.substr(shortNameDivider + 1));

				language = Utils::String::toLower(language.substr(0, shortNameDivider));
			}

			// Region fix
			if (search.fileRegion.empty() && (shortNameDivider != std::string::npos || region == "US"))
			{
				if (language == "es" && region == "mx")
					region = "mx";
				else if (language == "pt" && region == "br")
					region = "br";
				else if (language == "fr" || language == "es" || language == "ca" || language == "el" || language == "hu" || language == "it" || language == "sv" || language == "uk" || language == "gr" || language == "no" || language == "sw" || language == "nl" || language == "de" || language == "pl")
					region = "eu";
			}
		}

		if (search.fileLanguages.find(language) != search.fileLanguages.cend())
			romlang = language;
		else if (search.fileLanguages.size() == 1)
			romlang = *search.fileLanguages.cbegin();
		else
			romlang = region;

		if (game.hasAttribute("id"))
			result.set(Field::ScraperId, game.attribute("id"));
		else
			result.set(Field::ScraperId, "");

		// Name fallback: US, WOR(LD). ( Xpath: Data/jeu[0]/noms/nom[*] ).
		if (region == "jp" && language != "jp")
			result.set(Field::Name, findChildByAttributeList(game.child("noms"), "nom", "region", { region, "wor", "us", "ss", "eu", "jp" }).text());
		else
			result.set(Field::Name, findChildByAttributeList(game.child("noms"), "nom", "region", { romlang, region, "wor", "us", "ss", "eu", "jp" }).text());

		// Description fallback language: EN, WOR(LD)
		std::string description = findChildByAttributeList(game.child("synopsis"), "synopsis", "langue", { language, "en", "wor" }).text();

		if (!description.empty())
			result.set(Field::Desc, Utils::String::decodeXmlString(description));

		// Genre fallback language: EN. ( Xpath: Data/jeu[0]/genres/genre[*] )
		processGenres(game, language, result);

		processFamilies(game, language, result);

		// Get the date proper. The API returns multiple 'date' children nodes to the 'dates' main child of 'jeu'.
		// Date fallback: WOR(LD), US, SS, JP, EU
		std::string _date = findChildByAttributeList(game.child("dates"), "date", "region", { region, "wor", "us", "ss", "eu", "jp" }).text();

		// Date can be YYYY-MM-DD or just YYYY.
		if (_date.length() > 4)
			result.set(Field::ReleaseDate, _date);
		else if (_date.length() > 0)
			result.set(Field::ReleaseDate, _date);

		/// Developer for the game( Xpath: Data/jeu[0]/developpeur )
		std::string developer = game.child("developpeur").text();
		if (!developer.empty())
			result.set(Field::Developer, Utils::String::replace(developer, "&nbsp;", " "));

		// Publisher for the game ( Xpath: Data/jeu[0]/editeur )
		std::string publisher = game.child("editeur").text();
		if (!publisher.empty())
			result.set(Field::Publisher, Utils::String::replace(publisher, "&nbsp;", " "));

		// Players
		result.set(Field::Players, game.child("joueurs").text());

		if (game.child("systeme").hasAttribute("id"))
		{
			int systemId = game.child("systeme").integerAttribute("id");

			result.system = systemId;
		}

		if (game.child("note"))
		{
			result.hasNote = true;
			result.note = game.child("note").integerText();
		}

		if (game.child("sp2kcfg"))
			result.set(Field::Keys, game.child("sp2kcfg").text());

		if (game.child("medias"))
		{
			std::string first = romlang;
			std::string second = region;
			if (!search.region.empty())
			{
				second = romlang;
				first = search.region;
			}
			for (size_t i = 0; i < search.sources.size(); ++i)
				addMedia(result, game.child("medias"), i, search.sources[i], first, second);
		}

		games.push_back(result);
	}   // game

	return games;
}
