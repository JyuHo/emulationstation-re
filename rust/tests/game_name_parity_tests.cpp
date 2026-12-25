// Compares the names of the games in the lists and the jumps by letter made in Rust (es_game_shown_name, es_letters)
// with the C++ code they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldGameName.h"

#include "GameVersions.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <random>

// What the fields of the games need from the rest of ES
bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = false;
bool Settings::_PreloadMedias = false;
Settings::Settings() {}

Settings* Settings::getInstance()
{
	static Settings instance;
	return &instance;
}

std::string Settings::getString(const std::string&)
{
	return "";
}

bool Settings::getBool(const std::string&)
{
	return false;
}

Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

void GameVersions::invalidate() {}

namespace
{
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	void check(bool isSame, const std::string& what, const std::string& old, const std::string& now)
	{
		if (!isSame && ++failures <= 10)
			printf("FAILED %s\n  old '%s'\n  new '%s'\n", what.c_str(), old.c_str(), now.c_str());
	}

	MetaDataList randomFields()
	{
		static const std::vector<std::string> texts = { "", "RPG", "Nintendo", "\xC3\x89t\xC3\xA9", "a, b" };
		static const std::vector<std::string> numbers = { "", "0", "1", "2", "10", "1-4", "-1", "x" };
		static const std::vector<std::string> ratings = { "", "0", "0.05", "0.1", "0.3", "0.49", "0.5", "0.55", "0.7", "0.9", "1", "3", "-1", "x" };
		static const std::vector<std::string> dates = { "", "0", "not-a-date-time", "19940321T000000", "09991201T000000", "10000101T000000", "99980101T000000", "99990101T000000", "199", "20200101T101010" };
		static const std::vector<std::string> times = { "", "0", "-5", "1", "59", "60", "65", "3599", "3600", "3661", "86399", "86400", "109805", "400000", "x" };

		MetaDataList fields(GAME_METADATA);
		for (const MetaDataId id : { MetaDataId::Genre, MetaDataId::Developer, MetaDataId::Publisher })
			fields.set(id, pick(texts));
		for (const MetaDataId id : { MetaDataId::PlayCount, MetaDataId::Players })
			fields.set(id, pick(numbers));
		fields.set(MetaDataId::Rating, pick(ratings));
		fields.set(MetaDataId::ReleaseDate, pick(dates));
		fields.set(MetaDataId::GameTime, pick(times));
		return fields;
	}

	void testNames()
	{
		const std::string unknown = "Inconnu";
		for (int i = 0; i < 200000; i++)
		{
			const MetaDataList fields = randomFields();
			const MetaDataList source = randomFields();

			OldGameName::Game old;
			old.name = pick({ "", "Zelda", "\xED\x95\x9C\xEA\xB5\xAD", "[a] b" });
			old.system = pick({ "", "SNES", "Mega Drive" });
			old.flag = OldGameName::getLangFlag(pick({ "", "fr", "us", "xx" }));
			old.fields = [&fields](MetaDataId id)
			{ return fields.get(id); };
			old.source = [&source](MetaDataId id)
			{ return source.get(id); };
			for (size_t count = generator() % 3; count > 0; count--)
				old.tags.push_back(pick({ "T", "UU" }));
			old.icons = generator() % 3 == 0 ? 0 : generator() % 256;
			old.mSortId = generator() % 30;
			old.mShowFlags = static_cast<int>(generator() % 5) - 1;
			old.mShowTags = static_cast<int>(generator() % 5) - 1;
			old.mShowSystemName = generator() % 2;
			old.hasVersions = generator() % 2;
			old.isFavorite = generator() % 3 == 0;
			old.isFolder = generator() % 3 == 0;
			old.showFolderIcon = generator() % 2;

			const auto tags = Utils::RustText::views(old.tags);
			EsShownGame game = {};
			game.name = view(old.name);
			game.fields = fields.fields();
			game.source = source.fields();
			game.system = view(old.system);
			game.flag = view(old.flag);
			game.tags = { tags.data(), tags.size() };
			game.icons = old.icons;
			game.flagSide = old.mShowFlags;
			game.tagSide = old.mShowTags;
			game.hasSystem = old.mShowSystemName;
			game.hasVersions = old.hasVersions;
			game.isFavorite = old.isFavorite;
			game.isFolder = old.isFolder;
			game.hasFolderIcon = old.showFolderIcon;

			std::string now;
			es_game_shown_name(&game, old.mSortId, view(unknown), &now, Utils::RustText::append);
			const std::string before = old.shown();
			check(before == now, "name, sort " + std::to_string(old.mSortId), before, now);
		}
	}

	void testFlags()
	{
		std::vector<std::string> languages = { "", "xx", "f", "fra", "FR" };
		for (const auto& flag : OldGameName::langFlag)
			languages.push_back(flag.first);

		for (const std::string& language : languages)
		{
			std::string now;
			es_flag_icon(view(language), &now, Utils::RustText::append);
			check(OldGameName::getLangFlag(language) == now, "flag " + language, OldGameName::getLangFlag(language), now);
		}
	}

	void testLetters()
	{
		static const std::vector<std::string> names = { "", "a", "Abc", "b", "B2", "1942", "zoo", "[x]", " y", "\xC3\x89t\xC3\xA9", "\xC3\xA9t", "\xE9\x92\xA2", "\xE3\x81\x82",
			"\xED\x95\x9C\xEA\xB5\xAD", "\xED\x95\x98", "\xEA\xB0\x80", "\xE3\x84\xB1", "\xE3\x85\x8E", "\xE3\x85\x8F", "\xE3\x85\xA3", "\xFF", "\xED\x95" };

		for (int i = 0; i < 100000; i++)
		{
			std::vector<std::string> files(generator() % 12);
			for (std::string& file : files)
				file = pick(names);
			if (generator() % 2)
				std::sort(files.begin(), files.end());

			const auto views = Utils::RustText::views(files);
			const EsTexts all = { views.data(), views.size() };
			const std::vector<std::string> old = OldGameName::letters(files);
			std::vector<std::string> now;
			es_letters(all, &now, Utils::RustText::addItem);
			check(old == now, "letters", Utils::String::join(old, " "), Utils::String::join(now, " "));

			const std::string letter = !old.empty() && generator() % 4 ? pick(old) : pick({ "Q", "a", "\xE3\x85\x8F" });
			const int oldPlace = OldGameName::find(files, letter);
			const int newPlace = es_letters_find(all, view(letter));
			check(oldPlace == newPlace, "find " + letter, std::to_string(oldPlace), std::to_string(newPlace));

			const auto letterViews = Utils::RustText::views(old);
			const std::string name = pick(names);
			const int by = static_cast<int>(generator() % 7) - 3;
			const int oldNext = OldGameName::after(old, name, by);
			const int newNext = es_letters_after({ letterViews.data(), letterViews.size() }, view(name), by);
			check(oldNext == newNext, "after " + name, std::to_string(oldNext), std::to_string(newNext));
		}
	}
}   // namespace

int main()
{
	MetaDataList::initMetadata();
	testNames();
	testFlags();
	testLetters();
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
