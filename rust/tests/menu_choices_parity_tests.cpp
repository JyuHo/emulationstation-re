// Compares some choices of the menus and the games of the NetPlay lobby in Rust with the C++ code they replaced:
// GuiMenuSystemAudio.cpp, GuiScraperStartSettingsPage.cpp and GuiNetPlayGame.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	template <size_t Count>
	std::string joined(const std::string (&pieces)[Count], int most)
	{
		std::string result;
		for (int count = below(most); count > 0; --count)
			result += pieces[below(Count)];
		return result;
	}

	// addSystemAudioOptions
	void checkSounds()
	{
		static const std::string pieces[] = { "\t", "\t", "\t", "sink", " ", "HDMI", "bluez_card", "bluez_card.00", "2", "Été" };
		const std::string line = joined(pieces, 9);
		if (line.empty())
			return;

		std::vector<std::string> tokens;
		size_t start = 0;
		for (size_t end = line.find('\t'); end != std::string::npos; end = line.find('\t', start))
		{
			tokens.push_back(line.substr(start, end - start));
			start = end + 1;
		}
		tokens.push_back(line.substr(start));

		std::string vname = line;
		if (tokens.size() >= 2)
		{
			// a card that has nothing else keeps its name now
			const size_t first = tokens[1].find("bluez_card") != std::string::npos && tokens.size() > 2 ? 2 : 1;
			vname = "";
			for (size_t i = first; i < tokens.size(); i++)
			{
				if (i > first)
					vname += ' ';
				vname += tokens[i];
			}
		}
		std::string name;
		es_sound_name(view(line), &name, append);
		check(name == vname, "name of the sound device " + line);
		check(text(es_sound_id(view(line))) == tokens[0], "identifier of the sound device " + line);
	}

	void checkLanguages()
	{
		static const std::string expected[][2] = {
			{ "ar_YE", "العربية" },
			{ "ca_ES", "CATALÀ" },
			{ "cs_CZ", "ČEŠTINA" },
			{ "cy_GB", "CYMRAEG" },
			{ "de_DE", "DEUTSCH" },
			{ "el_GR", "ΕΛΛΗΝΙΚΆ" },
			{ "en_US", "ENGLISH (US)" },
			{ "en_GB", "ENGLISH (UK)" },
			{ "es_ES", "ESPAÑOL" },
			{ "es_MX", "ESPAÑOL MEXICANO" },
			{ "eu_ES", "EUSKARA" },
			{ "fi_FI", "SUOMI" },
			{ "fr_FR", "FRANÇAIS" },
			{ "gl_ES", "GALEGO" },
			{ "he_IL", "עברית" },
			{ "hu_HU", "MAGYAR" },
			{ "id_ID", "BAHASA INDONESIA" },
			{ "it_IT", "ITALIANO" },
			{ "ja_JP", "日本語" },
			{ "ko_KR", "한국어" },
			{ "nb_NO", "NORSK BOKMÅL" },
			{ "nl_NL", "NEDERLANDS" },
			{ "nn_NO", "NORSK NYNORSK" },
			{ "oc_FR", "OCCITAN" },
			{ "pl_PL", "POLSKI" },
			{ "pt_BR", "PORTUGUÊS BRASILEIRO" },
			{ "pt_PT", "PORTUGUÊS" },
			{ "ro_RO", "ROMÂNĂ" },
			{ "ru_RU", "РУССКИЙ" },
			{ "sk_SK", "SLOVENČINA" },
			{ "sv_SE", "SVENSKA" },
			{ "tr_TR", "TÜRKÇE" },
			{ "uk_UA", "УКРАЇНСЬКА" },
			{ "vi_VN", "TIẾNG VIỆT" },
			{ "zh_CN", "简体中文" },
			{ "zh_TW", "正體中文" },
		};
		check(es_language_count() == std::size(expected), "language count");
		for (size_t i = 0; i < es_language_count(); ++i)
		{
			EsText code{};
			EsText label{};
			bool isRtl = false;
			check(es_language_at(i, &code, &label, &isRtl), "language at");
			check(text(code) == expected[i][0], "language code " + expected[i][0]);
			check(text(label) == expected[i][1], "language label " + expected[i][0]);
			check(isRtl == (expected[i][0] == "ar_YE" || expected[i][0] == "he_IL"), "language direction " + expected[i][0]);
		}
		check(!es_language_at(std::size(expected), nullptr, nullptr, nullptr), "language past the end");

		static const std::string currents[] = { "", "fr", "fr_FR", "en", "en_US", "en_GB", "es", "es_ES", "ko", "ko_KR", "de_DE" };
		for (const auto& current : currents)
			for (const auto& entry : expected)
			{
				const std::string& code = entry[0];
				const bool oldSelected = current == code || (code == "en_US" && current == "en") ||
				    (code == "es_ES" && current == "es") || (code == "fr_FR" && current == "fr") ||
				    (code == "ko_KR" && current == "ko");
				check(es_language_selected(view(code), view(current)) == oldSelected, "language selected " + code + " with " + current);
			}
	}

	void checkLeftOut()
	{
		static const std::string names[] = { "ScreenScraper", "Steam", "IGDB", "zip", "7z", "nes" };
		std::vector<std::string> all;
		std::vector<std::string> kept;
		for (int count = below(7); count > 0; --count)
			all.push_back(names[below(std::size(names))]);
		for (int count = below(7); count > 0; --count)
			kept.push_back(names[below(std::size(names))]);

		std::string expected;
		for (const auto& name : all)
		{
			if (std::find(kept.cbegin(), kept.cend(), name) != kept.cend())
				continue;
			if (!expected.empty())
				expected += ';';
			expected += name;
		}
		const auto allViews = Utils::RustText::views(all);
		const auto keptViews = Utils::RustText::views(kept);
		std::string leftOut;
		es_choices_left_out({ allViews.data(), allViews.size() }, { keptViews.data(), keptViews.size() }, &leftOut, append);
		check(leftOut == expected, "left out: " + expected);
	}

	const std::map<std::string, std::string> coreList = {
		{ "Beetle NeoPop", "mednafen_ngp" },
		{ "Beetle PCE Fast", "pce" },
		{ "Beetle SuperGrafx", "mednafen_supergrafx" },
		{ "Beetle VB", "vb" },
		{ "Beetle WonderSwan", "mednafen_wswan" },
		{ "DOSBox-SVN", "dosbox" },
		{ "EightyOne", "81" },
		{ "FB Alpha 2012 Neo Geo", "fbalpha2012_neogeo" },
		{ "FB Alpha 2012", "fbalpha2012" },
		{ "FB Alpha", "fbalpha" },
		{ "FinalBurn Neo", "fbneo" },
		{ "Game & Watch", "gw" },
		{ "Genesis Plus GX", "genesisplusgx" },
		{ "MAME 2000", "imame4all" },
		{ "MAME 2003 (0.78)", "mame2003" },
		{ "MAME 2003-Plus", "mame078plus" },
		{ "MAME 2010", "mame0139" },
		{ "MAME 2014", "mame2014" },
		{ "PCSX-ReARMed", "pcsx_rearmed" },
		{ "Snes9x 2002", "pocketsnes" },
		{ "Snes9x 2010", "snes9x_next" },
		{ "TGB Dual", "tgbdual" },
		{ "VICE x64", "vice" },
	};

	std::string lower(std::string string)
	{
		string.resize(es_text_lower(reinterpret_cast<uint8_t*>(string.data()), string.size()));
		return string;
	}

	std::string replace(const std::string& string, const std::string& what, const std::string& with)
	{
		std::string result;
		es_text_replace(view(string), view(what), view(with), &result, append);
		return result;
	}

	std::string normalizeName(const std::string& name)
	{
		auto ret = lower(name);
		ret = replace(ret, "_", " ");
		ret = replace(ret, ".", "");
		ret = replace(ret, "'", "");
		std::string result;
		es_text_remove_parenthesis(view(ret), &result, append);
		return result;
	}

	void checkCore(const std::string& name)
	{
		const auto found = coreList.find(name);
		const std::string expected = found != coreList.cend() ? found->second : lower(replace(name, " ", "_"));
		std::string core;
		es_netplay_core(view(name), &core, append);
		check(core == expected, "core " + name);
	}

	void checkGame()
	{
		static const std::string pieces[] = { "Dr", ".", "'", "_", " ", " ", "Mario", "mario", "(USA)", "[!]", "(", ")", "É", "é", "2" };
		const std::string name = joined(pieces, 5);
		const std::string stem = joined(pieces, 5);
		const std::string wanted = normalizeName(joined(pieces, 5));
		const bool expected = normalizeName(name) == wanted || normalizeName(stem) == wanted || replace(normalizeName(name), " ", "") == replace(wanted, " ", "");
		check(es_netplay_is_game(view(name), view(stem), view(wanted)) == expected, "game " + name + " | " + stem + " | " + wanted);

		std::string normalized;
		es_netplay_game_name(view(name), &normalized, append);
		check(normalized == normalizeName(name), "name of the game " + name);
		checkCore(name);
	}
}   // namespace

int main()
{
	checkLanguages();
	for (const auto& core : coreList)
	{
		checkCore(core.first);
		checkCore(lower(core.first));
	}
	for (int i = 0; i < 500000; ++i)
	{
		checkSounds();
		checkLeftOut();
		checkGame();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
