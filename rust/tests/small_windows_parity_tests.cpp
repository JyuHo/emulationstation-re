// Compares the filters of the games, the missing BIOS files and the indexing of the games in Rust with the C++ code they
// replaced: GuiGamelistFilter.cpp, ApiSystemBios.cpp and GuiHashStart.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_filter_menu.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <map>
#include <random>
#include <string>
#include <tuple>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	struct Bios
	{
		std::string status;
		std::string md5;
		std::string path;
		bool operator==(const Bios&) const = default;
	};
	struct System
	{
		std::string name;
		std::vector<Bios> bios;
		bool operator==(const System&) const = default;
	};

	std::vector<std::string> split(const std::string& line)
	{
		std::vector<std::string> parts;
		es_text_split(view(line), ' ', false, &parts, Utils::RustText::addItem);
		return parts;
	}

	std::vector<System> oldBios(const std::vector<std::string>& lines)
	{
		std::vector<System> systems;
		System current;
		bool isCurrent = false;
		for (const auto& line : lines)
		{
			if (line.starts_with("> "))
			{
				if (isCurrent)
					systems.push_back(current);
				isCurrent = true;
				current.name = line.substr(2);
				current.bios.clear();
				continue;
			}
			const auto tokens = split(line);
			if (tokens.size() < 3)
				continue;
			Bios file = { tokens[0], tokens[1], tokens[2] };
			for (size_t i = 3; i < tokens.size(); i++)
				file.path += " " + tokens[i];
			current.bios.push_back(file);
		}
		if (isCurrent)
			systems.push_back(current);
		return systems;
	}

	std::vector<System> newBios(const std::vector<std::string>& lines)
	{
		std::vector<System> systems;
		const auto texts = views(lines);
		es_missing_bios(
		    { texts.data(), texts.size() }, &systems, [](void* systems, EsText name)
		    { static_cast<std::vector<System>*>(systems)->push_back({ text(name), {} }); },
		    [](void* systems, const EsMissingBios* file)
		    { static_cast<std::vector<System>*>(systems)->back().bios.push_back({ text(file->status), text(file->md5), text(file->path) }); });
		return systems;
	}

	void compareBios()
	{
		const std::string PIECES[] = { "> ", ">", " ", " ", "MISSING", "INVALID", "-", "0a1b", "bios/a.bin", "x" };
		std::vector<std::string> lines(below(8));
		for (auto& line : lines)
			for (size_t i = below(8); i > 0; i--)
				line += PIECES[below(std::size(PIECES))];
		check(oldBios(lines) == newBios(lines), "missing BIOS");

		const std::string md5 = PIECES[below(std::size(PIECES))];
		std::string sum;
		es_missing_bios_sum(view(md5), &sum, Utils::RustText::append);
		check(sum == (md5.empty() || md5 == "-" ? "" : " - MD5: " + md5), "sum " + md5);
	}

	std::string trim(const std::string& value)
	{
		return text(es_text_trim(view(value)));
	}

	using Rows = std::vector<std::pair<std::string, std::string>>;

	// Without the names that several genres have: only one was shown. Neither was a genre that ES does not know
	void compareGenres()
	{
		const std::string NAMES[] = { "Action", "Fight", "Fight / Vertical", "Shooter", "Shooter / Horizontal", "Board / Cards", "Race, Driving", "Race, Driving / Plane", "A/B", "A" };
		std::map<std::string, std::string> keys;
		std::vector<std::string> names;
		for (size_t i = below(10); i > 0; i--)
		{
			const std::string& name = NAMES[below(std::size(NAMES))];
			if (keys.emplace(name, name).second)
				names.push_back(name);
		}

		Rows oldRows;
		for (const auto& [name, key] : keys)
		{
			std::string label = name;
			const auto slash = label.find('/');
			if (slash != std::string::npos && keys.contains(trim(label.substr(0, slash))))
				label = "      " + trim(label.substr(slash + 1));
			oldRows.emplace_back(label, key);
		}

		std::pair<Rows, const std::vector<std::string>&> found = { {}, names };
		const auto texts = views(names);
		es_filter_genres({ texts.data(), texts.size() }, &found, [](void* context, size_t place, EsText name, bool isChild)
		    {
			auto* found = static_cast<std::pair<Rows, const std::vector<std::string>&>*>(context);
			found->first.emplace_back((isChild ? "      " : "") + text(name), found->second[place]); });
		check(oldRows == found.first, "genres");
	}

	void compareIndex()
	{
		const EsIndexed system = { .hasNetplay = below(2) == 0, .hasAchievements = below(2) == 0, .hasPlatform = below(2) == 0, .isOpen = below(2) == 0 };
		const bool netplay = below(2) == 0;
		const bool achievements = below(2) == 0;
		const bool anyOpen = system.isOpen || below(2) == 0;

		EsIndexRow old = EsIndexRow::Hidden;
		if ((netplay && system.hasNetplay) || (achievements && system.hasAchievements))
			old = (!anyOpen ? system.hasPlatform : system.isOpen && system.hasPlatform) ? EsIndexRow::Checked : EsIndexRow::Shown;
		check(old == es_index_row(system, netplay, achievements, anyOpen), "index");
	}

	void compareTags()
	{
		const std::pair<std::string, std::string> TAGS[] = { { "FINISHED", "\uF11E" }, { "IN PROGRESS", "\uF144" }, { "DROPPED", "\uF04C" }, { "ON HOLD", "\uF079" }, { "SLOW", "\uF071" }, { "NOT WORKING", "\uF057" }, { "BUGGY", "\uF070" }, { "LIKED", "\uF087" }, { "DISLIKED", "\uF088" }, { "OTHER", "" }, { "", "" } };
		std::string names;
		std::vector<std::string> old;
		for (size_t i = below(5); i > 0; i--)
		{
			const auto& [name, sign] = TAGS[below(std::size(TAGS))];
			names += (names.empty() ? "" : ",") + std::string(below(2), ' ') + name;
			if (!sign.empty())
				old.push_back(sign);
		}
		std::vector<std::string> signs;
		es_tag_signs(view(names), &signs, [](void* signs, EsText sign)
		    { Utils::RustText::addItem(signs, sign.data, sign.length); });
		check(old == signs, "tags " + names);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; i++)
	{
		compareBios();
		compareGenres();
		compareIndex();
		compareTags();
	}
	printf(failures == 0 ? "OK\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
