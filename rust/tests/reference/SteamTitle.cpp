// The C++ code that es-utils/src/steam*.rs replaced.
// Names and identifiers of the Steam scraper: the app id of a launcher file, the store language and
// the comparison of two titles.
#include "SteamStoreData.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace
{
	uint32_t parseAppId(const std::string& text)
	{
		if (text.empty() || text.size() > 10 || !std::all_of(text.cbegin(), text.cend(), [](unsigned char c)
		                                            { return std::isdigit(c); }))
			return 0;

		const unsigned long long value = std::stoull(text);
		return value <= UINT32_MAX ? static_cast<uint32_t>(value) : 0;
	}

	std::string removeAll(std::string text, const std::string& what)
	{
		for (auto pos = text.find(what); pos != std::string::npos; pos = text.find(what, pos))
			text.erase(pos, what.size());

		return text;
	}

	std::vector<std::string> titleWords(std::string title)
	{
		static const std::map<std::string, std::string> numerals = {
			{ "ii", "2" }, { "iii", "3" }, { "iv", "4" }, { "v", "5" }, { "vi", "6" }, { "vii", "7" }, { "viii", "8" }, { "ix", "9" }, { "x", "10" }
		};

		// (TM), (R), and the typographic and plain apostrophes, which are not word separators
		for (const char* ignored : { "\xE2\x84\xA2", "\xC2\xAE", "\xE2\x80\x99", "'" })
			title = removeAll(title, ignored);

		// the dashes and the non-breaking space are the usual non-ASCII separators
		for (const std::string separator : { "\xE2\x80\x93", "\xE2\x80\x94", "\xC2\xA0" })
			for (auto pos = title.find(separator); pos != std::string::npos; pos = title.find(separator, pos))
				title.replace(pos, separator.size(), " ");

		std::vector<std::string> words;
		std::string word;
		auto flush = [&]
		{
			if (word.empty())
				return;

			auto numeral = numerals.find(word);
			words.push_back(numeral == numerals.cend() ? word : numeral->second);
			word.clear();
		};

		for (const unsigned char c : title)
		{
			if (std::isalnum(c) || c >= 0x80)
				word += static_cast<char>(c < 0x80 ? std::tolower(c) : c);
			else
			{
				flush();
				if (c == '&')
					words.push_back("and");
			}
		}
		flush();

		return words;
	}

	void removeEdition(std::vector<std::string>& words)
	{
		static const std::set<std::string> edition = {
			"anniversary", "complete", "cut", "definitive", "deluxe", "directors", "edition", "enhanced", "final",
			"game", "gold", "goty", "hd", "of", "remastered", "special", "the", "ultimate", "year"
		};

		while (words.size() > 1 && edition.find(words.back()) != edition.cend())
			words.pop_back();
	}
}   // namespace

uint32_t OldSteamStore::appIdFromLauncher(const std::string& stem, const std::string& content)
{
	if (const uint32_t id = parseAppId(stem))
		return id;

	for (const std::string scheme : { "steam://rungameid/", "steam://run/", "-applaunch " })
	{
		auto start = content.find(scheme);
		if (start == std::string::npos)
			continue;

		start += scheme.size();
		auto end = start;
		while (end < content.size() && std::isdigit(static_cast<unsigned char>(content[end])))
			++end;

		return parseAppId(content.substr(start, end - start));
	}

	const char* blanks = " \t\r\n";
	const auto first = content.find_first_not_of(blanks);
	if (first == std::string::npos)
		return 0;

	return parseAppId(content.substr(first, content.find_last_not_of(blanks) - first + 1));
}

std::string OldSteamStore::languageFromLocale(const std::string& locale)
{
	static const std::map<std::string, std::string> languages = {
		{ "ar", "arabic" }, { "cs", "czech" }, { "de", "german" }, { "el", "greek" }, { "es", "spanish" },
		{ "es_MX", "latam" }, { "fi", "finnish" }, { "fr", "french" }, { "hu", "hungarian" }, { "id", "indonesian" },
		{ "it", "italian" }, { "ja", "japanese" }, { "ko", "koreana" }, { "nb", "norwegian" }, { "nl", "dutch" },
		{ "nn", "norwegian" }, { "pl", "polish" }, { "pt", "portuguese" }, { "pt_BR", "brazilian" }, { "ro", "romanian" },
		{ "ru", "russian" }, { "sv", "swedish" }, { "tr", "turkish" }, { "uk", "ukrainian" }, { "vi", "vietnamese" },
		{ "zh", "schinese" }, { "zh_TW", "tchinese" }
	};

	auto it = languages.find(locale.substr(0, 5));
	if (it == languages.cend())
		it = languages.find(locale.substr(0, locale.find('_')));

	return it == languages.cend() ? "english" : it->second;
}

bool OldSteamStore::isSameTitle(const std::string& left, const std::string& right)
{
	auto leftWords = titleWords(left);
	auto rightWords = titleWords(right);
	if (leftWords.empty() || rightWords.empty())
		return false;

	removeEdition(leftWords);
	removeEdition(rightWords);
	return leftWords == rightWords;
}
