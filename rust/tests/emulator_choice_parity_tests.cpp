// Compares the choice of the emulator of a game in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldEmulatorChoice.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(const char* what, const std::string& old, const std::string& now)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old: %s\n--- new: %s\n", what, old.c_str(), now.c_str());
	}

	void check(const char* what, int old, int now)
	{
		check(what, std::to_string(old), std::to_string(now));
	}

	// Few names, so the same one is often there twice, as an emulator and as a core
	std::string name()
	{
		static const char* NAMES[] = { "mame", "libretro", "fbneo", "auto", "Mame" };
		return NAMES[below(std::size(NAMES))];
	}

	std::string choice()
	{
		return below(4) == 0 ? "" : below(6) == 0 ? "gone" : name();
	}

	std::string command()
	{
		return below(2) == 0 ? "" : "run" + std::to_string(below(100)) + " %ROM%";
	}

	OldEmulatorChoice::System makeSystem()
	{
		OldEmulatorChoice::System system;
		const bool hasDefault = below(2) == 0;
		for (size_t count = below(5); count > 0; --count)
		{
			OldEmulatorChoice::EmulatorData emulator{ name(), command(), static_cast<uint32_t>(below(8)), {} };
			for (size_t cores = below(4); cores > 0; --cores)
				emulator.cores.push_back({ name(), command(), static_cast<uint32_t>(below(8)), below(4) == 0, hasDefault && below(4) == 0 });
			system.mEmulators.push_back(emulator);
		}
		system.chosenEmulator = choice();
		system.chosenCore = choice();
		return system;
	}

	// As EmulatorChoices.h, that needs the headers of ES
	struct Choices
	{
		std::vector<std::vector<EsCoreChoice>> cores;
		std::vector<EsEmulatorChoice> emulators;

		explicit Choices(const OldEmulatorChoice::System& system)
		{
			for (const auto& emulator : system.mEmulators)
			{
				auto& list = cores.emplace_back();
				for (const auto& core : emulator.cores)
					list.push_back({ view(core.name), view(core.customCommandLine), core.features, core.netplay, core.isDefault });
			}
			for (size_t i = 0; i < cores.size(); ++i)
			{
				const auto& emulator = system.mEmulators[i];
				emulators.push_back({ view(emulator.name), view(emulator.customCommandLine), emulator.features, { cores[i].data(), cores[i].size() } });
			}
		}

		EsEmulatorChoices get() const
		{
			return { emulators.data(), emulators.size() };
		}
	};

	void checkSystem()
	{
		auto system = makeSystem();
		const Choices choices(system);
		const EsEmulatorChoices list = choices.get();
		const std::string emulator = choice();
		const std::string core = choice();
		const auto features = static_cast<uint32_t>(below(8));

		for (const bool withDefault : { false, true })
		{
			check("emulator of a system", system.getEmulator(withDefault), text(es_system_emulator(list, view(system.chosenEmulator), withDefault)));
			check("core of a system", system.getCore(withDefault), text(es_system_core(list, view(system.chosenEmulator), view(system.chosenCore), withDefault)));
		}
		check("default emulator", system.getDefaultEmulator(), text(es_default_emulator(list)));
		check("default core", system.getDefaultCore(emulator), text(es_default_core(list, view(emulator))));
		check("command", system.getLaunchCommand(emulator, core), text(es_emulator_command(list, view(emulator), view(core))));
		check("feature", system.isFeatureSupported(emulator, core, features), es_emulator_supports(list, view(emulator), view(core), features));
		check("any netplay", system.isNetplaySupported() ? 1 : 0, es_any_core_has_netplay(list) ? 1 : 0);
		check("feature of a core", system.isSupportedByACore(features) ? 1 : 0, es_any_core_supports(list, features) ? 1 : 0);
		std::string names;
		es_emulators_with(list, features, &names, Utils::RustText::append);
		check("names", system.getCompatibleCoreNames(features), names);

		OldEmulatorChoice::Game game{ system, choice(), choice() };
		check("emulator of a game", game.getEmulator(), text(es_game_emulator(list, view(game.chosenEmulator))));
		check("core of a game", game.getCore(emulator), text(es_game_core(list, view(emulator), view(game.chosenCore))));
		check("netplay", game.isNetplaySupported(emulator, core) ? 1 : 0, es_emulator_has_netplay(list, view(emulator), view(core)) ? 1 : 0);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 300000; ++i)
		checkSystem();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
