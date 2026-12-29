// Checks and groups the same systems, looks for their neighbors and counts their games with the Rust code and with the C++
// code that it replaced (reference/OldSystemGroups.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_system_files.h"
#include "es_rust_system_groups.h"
#include "reference/OldSystemGroups.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <unistd.h>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261228);   // always the same data, so a failure can be reproduced

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void leave(void* context, size_t place) noexcept
	{
		static_cast<std::vector<std::string>*>(context)->push_back("parent " + std::to_string(place));
	}

	void leaveAlone(void* context, size_t place) noexcept
	{
		static_cast<std::vector<std::string>*>(context)->push_back("alone " + std::to_string(place));
	}

	void make(void* context, const EsSystemGroup* group) noexcept
	{
		std::string line = "group " + text(group->name) + " " + std::to_string(group->place) + (group->isHidden ? " hidden" : "");
		for (size_t i = 0; i < group->systems.count; i++)
			line += " " + std::to_string(group->systems.items[i]);
		static_cast<std::vector<std::string>*>(context)->push_back(line);
	}

	bool isVisible(void* context, size_t place) noexcept
	{
		return (*static_cast<const std::vector<old_groups::System>*>(context))[place].isVisible;
	}

	EsPlayedGame read(void* context, size_t place) noexcept
	{
		const old_groups::Game& game = (*static_cast<const std::vector<old_groups::Game>*>(context))[place];
		return { game.favorite, game.hidden, view(game.playCount), view(game.gameTime), view(game.lastPlayed) };
	}

	bool compareSystems()
	{
		static const std::vector<std::string> names = { "arcade", "Arcade", "cps1", "cps2", "neogeo", "megadrive", "sega32x", "ports", "doom", "été", "snes" };
		static const std::vector<std::string> groups = { "", "", "arcade", "arcade", "megadrive", "ports", "été", "Snes", "nothing" };
		std::vector<old_groups::System> systems(below(12) + 1);
		std::vector<EsGroupMember> members;
		for (auto& system : systems)
		{
			system = { pick(names), pick(groups), below(8) == 0, below(6) == 0, below(6) == 0, below(3) == 0 };
			members.push_back({ view(system.name), view(system.group), system.isCollection, system.isGroup, system.isUngrouped });
		}
		std::set<std::string> hidden;
		for (size_t count = below(4); count > 0; --count)
			hidden.insert(below(2) ? pick(names) : pick(groups));
		std::vector<EsText> hiddenTexts;
		for (const auto& name : hidden)
			hiddenTexts.push_back(view(name));
		const EsGroupMembers list{ members.data(), members.size() };
		const EsTexts hiddenNames{ hiddenTexts.data(), hiddenTexts.size() };

		const bool hidesAlone = below(2) == 0;
		std::vector<std::string> made;
		const EsGroupsHost host{ &made, leave, leaveAlone, make };
		es_system_groups(list, hiddenNames, hidesAlone, &host);
		bool same = made == old_groups::createGroupedSystems(systems, hidden, hidesAlone);

		std::vector<std::string> found;
		es_system_group_names(list, hiddenNames, &found, Utils::RustText::addItem);
		const auto old = old_groups::getAllGroupNames(systems, hidden);
		same = same && found == std::vector<std::string>(old.cbegin(), old.cend());

		const bool hasVisible = std::any_of(systems.cbegin(), systems.cend(), [](const auto& system)
		    { return system.isVisible; });
		for (size_t from = 0; from < systems.size(); from++)
		{
			const ptrdiff_t next = es_system_neighbor(systems.size(), from, true, &systems, isVisible);
			const ptrdiff_t previous = es_system_neighbor(systems.size(), from, false, &systems, isVisible);
			same = same && next == (hasVisible ? old_groups::getNext(systems, from) : -1) && previous == (hasVisible ? old_groups::getPrev(systems, from) : -1);
		}
		return same;
	}

	bool compareGames()
	{
		static const std::vector<std::string> numbers = { "", "0", "1", "2", "7", "7", "-3", "120", "3600", "x", "12.5" };
		static const std::vector<std::string> dates = { "", "", "20240101T000000", "20231231T235959", "20240101T000001", "not-a-date-time" };
		std::vector<old_groups::Game> games(below(12));
		for (auto& game : games)
			game = { below(4) == 0, below(4) == 0, pick(numbers), below(3) ? "" : pick(numbers), pick(dates) };

		std::string last;
		const EsGameTotals now = es_system_totals(games.size(), &games, read, &last, Utils::RustText::append);
		const auto old = old_groups::getGameCountInfo(games, [](const std::string& number)
		    { return std::atoi(number.c_str()); });
		return now.favorites == old.favoriteCount && now.hidden == old.hiddenCount && now.played == old.gamesPlayed && now.times == old.playCount && now.seconds == old.playTime && now.mostPlayed == old.mostPlayed && last == old.lastPlayedDate;
	}

	std::string generic(const std::string& path)
	{
		std::string out;
		es_path_generic(view(path), &out, Utils::RustText::append);
		return out;
	}

	std::string canonical(const std::string& path)
	{
		std::string out;
		es_path_normalize(view(path), &out, Utils::RustText::append);
		return out;
	}

	bool compareDescriptions(const std::string& home)
	{
		static const std::vector<std::string> pieces = { "~", "/", "/", "//", "\\", "..", ".", "there", "there", "none", "été" };
		std::string written = below(3) == 0 ? home : below(2) ? "~" : "";
		for (size_t count = below(6); count > 0; --count)
			written += pick(pieces);
		const std::string name = below(8) ? "nes" : "";
		const std::string command = below(8) ? "play" : "";
		const bool hasExtensions = below(8) != 0;
		const bool needsFolder = below(3) != 0;

		std::string folder;
		const EsDescribedSystem system{ view(name), view(written), view(command), hasExtensions };
		const EsGamePlaces places{ view(home), {} };
		const EsSystemVerdict now = es_system_check(&system, &places, needsFolder, below(2) == 0, &folder, Utils::RustText::append);

		std::string path = written;
		old_groups::checkSystem(name, path, command, hasExtensions, home, needsFolder, false, generic, canonical);
		std::error_code error;
		const bool exists = std::filesystem::exists(path, error);
		path = written;
		const int old = old_groups::checkSystem(name, path, command, hasExtensions, home, needsFolder, exists, generic, canonical);
		return now == old && folder == path;
	}
}   // namespace

int main()
{
	const std::filesystem::path home = std::filesystem::temp_directory_path() / ("es-system-groups-" + std::to_string(getpid()));
	std::filesystem::create_directories(home / "there/there");
	constexpr int ROUNDS = 100000;
	int failures = 0;
	for (int round = 0; round < ROUNDS; ++round)
	{
		const bool sameSystems = compareSystems();
		const bool sameGames = compareGames();
		const bool sameDescriptions = compareDescriptions(home.string());
		if ((!sameSystems || !sameGames || !sameDescriptions) && ++failures <= 10)
			std::fprintf(stderr, "round %d: groups %d, games %d, descriptions %d\n", round, sameSystems, sameGames, sameDescriptions);
	}
	std::filesystem::remove_all(home);
	std::printf("%d lists of systems and of games compared, %d are different\n", ROUNDS, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
