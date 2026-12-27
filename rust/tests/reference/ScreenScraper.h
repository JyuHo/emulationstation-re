#pragma once
#ifndef ES_REFERENCE_SCREEN_SCRAPER_H
#define ES_REFERENCE_SCREEN_SCRAPER_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Utils
{
	namespace Xml
	{
		class Document;
	}
}   // namespace Utils

enum class Field
{
	ScraperId,
	Name,
	Desc,
	Genre,
	GenreIds,
	Family,
	ReleaseDate,
	Developer,
	Publisher,
	Players,
	Keys
};

struct OldGame
{
	void set(Field field, const std::string& value)
	{
		fields[field] = value;
	}

	std::map<Field, std::string> fields;
	std::map<size_t, std::pair<std::string, std::string>> urls;   // the address and the extension
	bool isForAdults = false;
	bool hasNote = false;
	int note = 0;
	int system = -1;
};

struct OldSearch
{
	std::set<std::string> fileLanguages;
	std::string fileRegion;
	std::string locale;
	std::string region;
	std::vector<std::string> sources;
	bool fast = false;
};

// The C++ code of the scraper of ScreenScraper that es-utils/src/screen_scraper.rs replaced.
std::vector<OldGame> oldScreenScraperGames(const Utils::Xml::Document& xmldoc, const OldSearch& search);

#endif   // ES_REFERENCE_SCREEN_SCRAPER_H
