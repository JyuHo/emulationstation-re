// Checks the feature checks, system selection, media paths and version rules of Rust against the C++ code they
// replaced (written as synthetic models here). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_game_media_paths.h"
#include "es_rust_system_feature_checks.h"
#include "es_rust_system_selection.h"
#include "reference/OldGameMedias.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20270101);
	size_t failures = 0;

	size_t below(size_t count)
	{
		return count == 0 ? 0 : generator() % count;
	}

	std::string pick(const std::vector<std::string>& values)
	{
		return values[below(values.size())];
	}

	void check(bool same, const char* what, const std::string& detail = "")
	{
		if (!same && ++failures <= 20)
			printf("FAIL %s %s\n", what, detail.c_str());
	}

	const std::vector<std::string> NAMES = { "nes", "snes", "arcade", "Arcade", "megadrive", "favorites", "recent", "group", "child", "été", "a\0b", "\xffsys", "" };
	const std::vector<std::string> BYTES = { "", "a", "A", "/r/a.png", "/r/b.jpg", "/r/c.mp4", "/r/d.pdf", "/r/e.mp3", "/r/f.p8", "x\0y", "\xff\xfe", "été", "a b" };

	// ================= Feature checks =================

	struct OldFeature
	{
		int32_t order = 0;
		std::string token;
	};

	struct OldCore
	{
		std::string name;
		uint32_t features = 0;
		bool netplay = false;
		std::vector<OldFeature> customs;
	};

	struct OldEmulator
	{
		std::string name;
		uint32_t features = 0;
		std::vector<OldFeature> customs;
		std::vector<OldCore> cores;
	};

	struct OldFeatureSystem
	{
		std::string name;
		bool collection = false;
		bool platformIgnore = false;
		bool gameSystem = true;
		bool groupSystem = false;
		bool hasEnv = true;
		std::string group;
		std::string launch;
		std::vector<OldEmulator> emulators;
		int32_t cache = -1;
		std::string defaultEmulator;
		std::string defaultCore;
	};

	struct OldFeatureModel
	{
		bool loaded = false;
		std::vector<OldFeatureSystem> systems;
	};

	const char* const CHEEVOS_LIST[] = {
		"megadrive", "n64", "snes", "gb", "gba", "gbc", "nes", "fds", "pcengine", "megacd", "segacd", "sega32x", "mastersystem",
		"atarilynx", "lynx", "ngp", "gamegear", "pokemini", "atari2600", "fbneo", "fbn", "virtualboy", "pcfx", "tg16", "famicom", "msx1",
		"psx", "sg-1000", "sg1000", "coleco", "colecovision", "atari7800", "wonderswan", "pc88", "saturn", "3do", "apple2", "neogeo",
		"arcade", "mame", "nds", "megadrive-japan", "pcenginecd", "supergrafx", "supervision", "snes-msu1", "amstradcpc",
		"dreamcast", "psp", "jaguar", "intellivision", "vectrex", "megaduck", "arduboy", "wasm4", "ps2", "gamecube", "wii", "channelf",
		"o2em", "uzebox"
	};

	bool oldHasFeatures(const OldFeatureModel& model, const OldFeatureSystem& system)
	{
		if (system.collection || system.platformIgnore)
			return false;
		for (const auto& emulator : system.emulators)
		{
			for (const auto& core : emulator.cores)
				if (core.features != 0 || !core.customs.empty())
					return true;
			if (emulator.features != 0 || !emulator.customs.empty())
				return true;
		}
		return !model.loaded;
	}

	std::string oldResolve(const std::string& name, const std::string& fallback)
	{
		return name.empty() || name == "auto" ? fallback : name;
	}

	std::vector<OldFeature> oldGetCustomFeatures(const OldFeatureModel& model, const OldFeatureSystem& system, std::string emulatorName, std::string coreName)
	{
		emulatorName = oldResolve(emulatorName, system.defaultEmulator);
		coreName = oldResolve(coreName, system.defaultCore);
		std::vector<OldFeature> ret;
		for (const auto& emulator : system.emulators)
		{
			if (emulator.name == emulatorName)
			{
				for (const auto& feature : emulator.customs)
					ret.push_back(feature);
				for (const auto& core : emulator.cores)
					if (coreName == core.name)
						for (const auto& feature : core.customs)
							ret.push_back(feature);
				break;
			}
		}
		std::stable_sort(ret.begin(), ret.end(), [](const OldFeature& a, const OldFeature& b)
		    { return a.order < b.order; });
		return ret;
	}

	bool oldIsFeatureSupported(const OldFeatureModel& model, const OldFeatureSystem& system, std::string emulatorName, std::string coreName, uint32_t feature)
	{
		emulatorName = oldResolve(emulatorName, system.defaultEmulator);
		coreName = oldResolve(coreName, system.defaultCore);
		int supported = -1;
		for (const auto& emulator : system.emulators)
		{
			if (emulator.name != emulatorName)
				continue;
			supported = 0;
			bool coreSupported = false;
			for (const auto& core : emulator.cores)
				if (core.name == coreName && (core.features & feature) == feature)
					coreSupported = true;
			supported = coreSupported || (emulator.features & feature) == feature ? 1 : 0;
			break;
		}
		return supported < 0 ? !model.loaded : supported == 1;
	}

	bool oldIsNetplaySupported(const OldFeatureModel& model, const OldFeatureSystem& system)
	{
		for (const auto& emulator : system.emulators)
			for (const auto& core : emulator.cores)
				if (core.netplay)
					return true;
		if (!system.gameSystem)
			return false;
		if (!model.loaded)
			return system.hasEnv && system.launch.find("%NETPLAY%") != std::string::npos;
		return false;
	}

	bool oldIsCheevosSupported(OldFeatureModel& model, size_t index)
	{
		OldFeatureSystem& system = model.systems[index];
		if (system.collection)
			return false;
		if (system.cache < 0)
		{
			system.cache = 0;
			if (system.groupSystem)
			{
				std::string groupName = system.name;
				for (size_t i = 0; i < model.systems.size(); ++i)
				{
					if (i == index || !model.systems[i].hasEnv || model.systems[i].group != groupName)
						continue;
					if (oldIsCheevosSupported(model, i))
					{
						model.systems[index].cache = 1;
						return true;
					}
				}
				return false;
			}
			if (!model.loaded)
			{
				std::set<std::string> cheevos(std::begin(CHEEVOS_LIST), std::end(CHEEVOS_LIST));
				if (cheevos.find(system.name) != cheevos.end())
					system.cache = 1;
				return system.cache != 0;
			}
			bool any = false;
			for (const auto& emulator : system.emulators)
				for (const auto& core : emulator.cores)
					if ((core.features & 131072) == 131072)
						any = true;
			system.cache = any ? 1 : 0;
		}
		return system.cache != 0;
	}

	struct FeatureContext
	{
		OldFeatureModel* model = nullptr;
		int* cache = nullptr;
	};

	EsSystemFeatureChecksHost featureBaseHost();

	EsSystemFeatureChecksHost featureHost(FeatureContext& context)
	{
		EsSystemFeatureChecksHost host = featureBaseHost();
		host.context = &context;
		return host;
	}

	EsSystemFeatureChecksHost featureBaseHost()
	{
		static const EsSystemFeatureChecksHost host = {
			nullptr,
			[](void*, void* system) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->collection; },
			[](void*, void* system) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->platformIgnore; },
			[](void*, void* system) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->gameSystem; },
			[](void*, void* system) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->groupSystem; },
			[](void* context) noexcept
			{ return static_cast<FeatureContext*>(context)->model->loaded; },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldFeatureSystem*>(system)->name; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{
			    OldFeatureSystem* data = static_cast<OldFeatureSystem*>(system);
			    if (!data->hasEnv)
				    return false;
			    append(out, reinterpret_cast<const uint8_t*>(data->group.data()), data->group.size());
			    return true;
			},
			[](void*, void* system, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldFeatureSystem*>(system)->defaultEmulator; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldFeatureSystem*>(system)->defaultCore; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{
			    OldFeatureSystem* data = static_cast<OldFeatureSystem*>(system);
			    if (!data->hasEnv)
				    return false;
			    append(out, reinterpret_cast<const uint8_t*>(data->launch.data()), data->launch.size());
			    return true;
			},
			[](void*, void* system) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators.size(); },
			[](void*, void* system, size_t emulator, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldFeatureSystem*>(system)->emulators[emulator].name; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, size_t emulator) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].features; },
			[](void*, void* system, size_t emulator) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].customs.size(); },
			[](void*, void* system, size_t emulator, void* out, EsCustomFeatureAdd add) noexcept
			{
			    for (const OldFeature& feature : static_cast<OldFeatureSystem*>(system)->emulators[emulator].customs)
				    add(out, &feature);
			},
			[](void*, const void* feature) noexcept
			{ return static_cast<const OldFeature*>(feature)->order; },
			[](void*, void* system, size_t emulator) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores.size(); },
			[](void*, void* system, size_t emulator, size_t core, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores[core].name; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, size_t emulator, size_t core) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores[core].features; },
			[](void*, void* system, size_t emulator, size_t core) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores[core].netplay; },
			[](void*, void* system, size_t emulator, size_t core) noexcept
			{ return static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores[core].customs.size(); },
			[](void*, void* system, size_t emulator, size_t core, void* out, EsCustomFeatureAdd add) noexcept
			{
			    for (const OldFeature& feature : static_cast<OldFeatureSystem*>(system)->emulators[emulator].cores[core].customs)
				    add(out, &feature);
			},
			[](void* context) noexcept
			{ return static_cast<FeatureContext*>(context)->model->systems.size(); },
			[](void* context, size_t place) noexcept -> void*
			{
			    OldFeatureModel* model = static_cast<FeatureContext*>(context)->model;
			    return place < model->systems.size() ? &model->systems[place] : nullptr;
			},
			[](void* context, int32_t value) noexcept
			{
			    FeatureContext* data = static_cast<FeatureContext*>(context);
			    if (data->cache != nullptr)
				    *data->cache = value;
			},
			[](void* context, void* system) noexcept
			{
			    FeatureContext* data = static_cast<FeatureContext*>(context);
			    OldFeatureSystem* other = static_cast<OldFeatureSystem*>(system);
			    FeatureContext child{ data->model, &other->cache };
			    EsSystemFeatureChecksHost host = featureHost(child);
			    return es_system_cheevos_supported(&host, other, other->cache);
			},
		};
		return host;
	}

	struct FeatureOut
	{
		int32_t order;
		std::string token;
	};

	void addFeatureOut(void* out, const void* feature) noexcept
	{
		const OldFeature* value = static_cast<const OldFeature*>(feature);
		static_cast<std::vector<FeatureOut>*>(out)->push_back({ value->order, value->token });
	}

	OldFeature randomFeature()
	{
		return { static_cast<int32_t>(below(7)) - 3, pick({ "A", "B", "C", "x\0y", "\xff", "option" }) };
	}

	OldFeatureModel randomFeatureModel()
	{
		OldFeatureModel model;
		model.loaded = below(3) != 0;
		const size_t count = 1 + below(5);
		for (size_t i = 0; i < count; ++i)
		{
			OldFeatureSystem system;
			system.name = pick(NAMES);
			system.collection = below(7) == 0;
			system.platformIgnore = below(8) == 0;
			system.gameSystem = below(6) != 0;
			system.groupSystem = below(5) == 0;
			system.hasEnv = below(6) != 0;
			system.group = pick(NAMES);
			system.launch = below(2) ? "run %ROM%" : (below(2) ? "run %NETPLAY% %ROM%" : "play");
			system.defaultEmulator = below(4) == 0 ? "" : pick({ "libretro", "mame", "auto", "gone", "é\0mu" });
			system.defaultCore = below(4) == 0 ? "" : pick({ "core", "fbneo", "auto", "gone", "noyau" });
			system.cache = below(3) == 0 ? 1 : -1;
			const size_t emulators = below(4);
			for (size_t e = 0; e < emulators; ++e)
			{
				OldEmulator emulator;
				emulator.name = below(4) == 0 ? system.defaultEmulator : pick({ "libretro", "mame", "retroarch", "mame", "é\0mu" });
				emulator.features = below(4) == 0 ? 0 : static_cast<uint32_t>(below(16));
				for (size_t f = below(3); f > 0; --f)
					emulator.customs.push_back(randomFeature());
				const size_t cores = below(4);
				for (size_t c = 0; c < cores; ++c)
				{
					OldCore core;
					core.name = below(4) == 0 ? system.defaultCore : pick({ "core", "fbneo", "mame2003", "core" });
					core.features = below(3) == 0 ? 0 : static_cast<uint32_t>(below(16) | (below(3) == 0 ? 131072u : 0u));
					core.netplay = below(5) == 0;
					for (size_t f = below(3); f > 0; --f)
						core.customs.push_back(randomFeature());
					emulator.cores.push_back(core);
				}
				system.emulators.push_back(emulator);
			}
			model.systems.push_back(system);
		}
		return model;
	}

	std::vector<OldFeatureSystem> copyFeatures(const OldFeatureModel& model)
	{
		return model.systems;
	}

	void compareFeatures()
	{
		OldFeatureModel base = randomFeatureModel();
		OldFeatureModel old = base;
		OldFeatureModel now = base;
		const size_t picked = below(base.systems.size());

		auto context = FeatureContext{ &now, nullptr };
		auto host = featureHost(context);

		for (size_t i = 0; i < base.systems.size(); ++i)
		{
			OldFeatureModel oldCopy = old;
			OldFeatureModel nowCopy = now;
			FeatureContext ctx{ &nowCopy, &nowCopy.systems[i].cache };
			EsSystemFeatureChecksHost localHost = featureHost(ctx);
			const bool sameHas = oldHasFeatures(oldCopy, oldCopy.systems[i]) == es_system_has_features(&localHost, &nowCopy.systems[i]);
			check(sameHas, "hasFeatures", base.systems[i].name);
		}

		const std::vector<std::string> choices = { "", "auto", "libretro", "mame", "gone" };
		for (int t = 0; t < 40; ++t)
		{
			const std::string emulator = pick(choices);
			const std::string core = pick(choices);
			const uint32_t feature = static_cast<uint32_t>(below(32));
			const auto oldCustoms = oldGetCustomFeatures(old, old.systems[picked], emulator, core);
			std::vector<FeatureOut> nowCustoms;
			es_system_custom_features(&host, &now.systems[picked], view(emulator), view(core), &nowCustoms, addFeatureOut);
			bool same = oldCustoms.size() == nowCustoms.size();
			for (size_t i = 0; same && i < oldCustoms.size(); ++i)
				same = oldCustoms[i].order == nowCustoms[i].order && oldCustoms[i].token == nowCustoms[i].token;
			check(same, "getCustomFeatures");

			const bool oldSupported = oldIsFeatureSupported(old, old.systems[picked], emulator, core, feature);
			const bool nowSupported = es_system_feature_supported(&host, &now.systems[picked], view(emulator), view(core), feature);
			check(oldSupported == nowSupported, "isFeatureSupported");
		}

		check(oldIsNetplaySupported(old, old.systems[picked]) == es_system_netplay_supported(&host, &now.systems[picked]), "isNetplaySupported");

		// Cheevos with caches, group recursion and the list of systems.
		for (size_t i = 0; i < base.systems.size(); ++i)
		{
			OldFeatureModel oldCheevos = base;
			OldFeatureModel nowCheevos = base;
			const bool oldResult = oldIsCheevosSupported(oldCheevos, i);
			int32_t cached = nowCheevos.systems[i].cache;
			FeatureContext ctx{ &nowCheevos, &nowCheevos.systems[i].cache };
			EsSystemFeatureChecksHost localHost = featureHost(ctx);
			const bool nowResult = es_system_cheevos_supported(&localHost, &nowCheevos.systems[i], cached);
			check(oldResult == nowResult, "isCheevosSupported", base.systems[i].name);
			bool sameCaches = oldCheevos.systems.size() == nowCheevos.systems.size();
			for (size_t k = 0; sameCaches && k < oldCheevos.systems.size(); ++k)
				sameCaches = oldCheevos.systems[k].cache == nowCheevos.systems[k].cache;
			check(sameCaches, "isCheevosSupported cache");
		}

		// Null handles are guarded by the FFI.
		check(!es_system_has_features(&host, nullptr), "hasFeatures null");
		check(!es_system_feature_supported(&host, nullptr, view(""), view(""), 1), "supported null");
		check(!es_system_netplay_supported(&host, nullptr), "netplay null");
		check(!es_system_cheevos_supported(&host, nullptr, -1), "cheevos null");
		std::vector<FeatureOut> none;
		es_system_custom_features(&host, nullptr, view(""), view(""), &none, addFeatureOut);
		check(none.empty(), "customs null");
	}

	// ================= System selection =================

	struct OldSelectSystem
	{
		std::string name;
		bool collection = false;
		bool groupSystem = false;
		bool gameSystem = true;
		bool hidden = false;
		bool theme = true;
		bool hasEnv = true;
		bool autoUngroup = false;
		std::string group;
		int32_t totalGames = 0;
	};

	struct OldSelectModel
	{
		std::vector<OldSelectSystem> systems;
		std::map<std::string, bool> settings;
		bool uiFull = true;
		bool loadEmpty = false;
		size_t randomValue = 0;
	};

	std::string oldGroupOf(const OldSelectSystem& system)
	{
		return system.hasEnv ? system.group : "";
	}

	bool oldIsUngrouped(const OldSelectModel& model, const OldSelectSystem& system)
	{
		auto get = [&](const std::string& key)
		{ auto it = model.settings.find(key); return it != model.settings.end() && it->second; };
		return get(oldGroupOf(system) + ".ungroup") || get(system.name + ".ungroup");
	}

	bool oldIsGroupChild(const OldSelectModel& model, const OldSelectSystem& system)
	{
		return !oldGroupOf(system).empty() && !system.autoUngroup && !oldIsUngrouped(model, system);
	}

	bool oldIsVisible(const OldSelectModel& model, const OldSelectSystem& system)
	{
		if (system.collection)
		{
			if (system.name != "favorites" && !model.uiFull && system.totalGames == 0)
				return false;
			return true;
		}
		if (oldIsGroupChild(model, system))
			return false;
		if (!system.hidden && (model.loadEmpty || system.totalGames > 0))
			return true;
		return false;
	}

	std::set<std::string> oldGroupChildNames(const OldSelectModel& model, const std::string& groupName)
	{
		std::set<std::string> names;
		for (const auto& system : model.systems)
			if (system.hasEnv && system.group == groupName)
				names.insert(system.name);
		return names;
	}

	const OldSelectSystem* oldParentGroup(const OldSelectModel& model, const OldSelectSystem& system)
	{
		if (!oldIsGroupChild(model, system) || system.groupSystem)
			return &system;
		for (const auto& other : model.systems)
			if (other.groupSystem && other.name == system.group)
				return &other;
		return &system;
	}

	const OldSelectSystem* oldRandomSystem(const OldSelectModel& model)
	{
		std::vector<const OldSelectSystem*> visible;
		for (const auto& system : model.systems)
			if (system.gameSystem && oldIsVisible(model, system))
				visible.push_back(&system);
		if (visible.empty())
			return nullptr;
		size_t index = visible.size() <= 1 ? 0 : model.randomValue % visible.size();
		return visible[index];
	}

	const OldSelectSystem* oldFindSystem(const OldSelectModel& model, const std::string& name)
	{
		for (const auto& system : model.systems)
			if (es_text_compare_ignore_case(view(system.name), view(name)) == 0)
				return &system;
		return nullptr;
	}

	const OldSelectSystem* oldFirstVisible(const OldSelectModel& model)
	{
		for (const auto& system : model.systems)
			if (system.theme && oldIsVisible(model, system))
				return &system;
		return nullptr;
	}

	struct SelectionContext
	{
		OldSelectModel* model = nullptr;
		std::vector<std::string> calls;
	};

	EsSystemSelectionHost selectionBaseHost();

	EsSystemSelectionHost selectionHost(SelectionContext& context)
	{
		EsSystemSelectionHost host = selectionBaseHost();
		host.context = &context;
		return host;
	}

	EsSystemSelectionHost selectionBaseHost()
	{
		static const EsSystemSelectionHost host = {
			nullptr,
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->collection; },
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->groupSystem; },
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->gameSystem; },
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->hidden; },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{ const std::string& value = static_cast<OldSelectSystem*>(system)->name; append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size()); },
			[](void*, void* system, void* out, EsAppend append) noexcept
			{
			    OldSelectSystem* data = static_cast<OldSelectSystem*>(system);
			    if (!data->hasEnv)
				    return false;
			    append(out, reinterpret_cast<const uint8_t*>(data->group.data()), data->group.size());
			    return true;
			},
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->autoUngroup; },
			[](void* context, EsText key) noexcept
			{
			    OldSelectModel* model = static_cast<SelectionContext*>(context)->model;
			    auto it = model->settings.find(text(key));
			    return it != model->settings.end() && it->second;
			},
			[](void* context) noexcept
			{ return static_cast<SelectionContext*>(context)->model->uiFull; },
			[](void* context) noexcept
			{ return static_cast<SelectionContext*>(context)->model->loadEmpty; },
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->totalGames; },
			[](void*, void* system) noexcept
			{ return static_cast<OldSelectSystem*>(system)->theme; },
			[](void* context) noexcept
			{ return static_cast<SelectionContext*>(context)->model->systems.size(); },
			[](void* context, size_t place) noexcept -> void*
			{
			    OldSelectModel* model = static_cast<SelectionContext*>(context)->model;
			    return place < model->systems.size() ? &model->systems[place] : nullptr;
			},
			[](void* context, size_t count) noexcept
			{
			    SelectionContext* data = static_cast<SelectionContext*>(context);
			    data->calls.push_back("random");
			    return count <= 1 ? 0 : data->model->randomValue % count;
			},
		};
		return host;
	}

	OldSelectModel randomSelectModel()
	{
		OldSelectModel model;
		const size_t count = below(8);
		for (size_t i = 0; i < count; ++i)
		{
			OldSelectSystem system;
			system.name = pick(NAMES);
			system.collection = below(5) == 0;
			system.groupSystem = below(5) == 0;
			system.gameSystem = below(3) != 0;
			system.hidden = below(4) == 0;
			system.theme = below(2) == 0;
			system.hasEnv = below(5) != 0;
			system.autoUngroup = below(6) == 0;
			system.group = pick(NAMES);
			system.totalGames = static_cast<int32_t>(below(5));
			model.systems.push_back(system);
		}
		for (int i = 0; i < 4; ++i)
		{
			std::string key = pick(NAMES);
			if (below(2))
				key += ".ungroup";
			model.settings[key] = below(2) == 0;
		}
		model.uiFull = below(2) == 0;
		model.loadEmpty = below(2) == 0;
		model.randomValue = below(1000);
		return model;
	}

	void compareSelection()
	{
		OldSelectModel old = randomSelectModel();
		OldSelectModel now = old;
		SelectionContext context{ &now, {} };
		EsSystemSelectionHost host = selectionHost(context);

		for (size_t i = 0; i < old.systems.size(); ++i)
		{
			check(oldIsUngrouped(old, old.systems[i]) == es_system_is_ungrouped(&host, &now.systems[i]), "isUngrouped");
			check(oldIsGroupChild(old, old.systems[i]) == es_system_is_group_child(&host, &now.systems[i]), "isGroupChildSystem");
			check(oldIsVisible(old, old.systems[i]) == es_system_is_visible(&host, &now.systems[i]), "isVisible");
			const auto* oldParent = oldParentGroup(old, old.systems[i]);
			void* nowParent = es_system_parent_group(&host, &now.systems[i]);
			check(nowParent != nullptr && static_cast<OldSelectSystem*>(nowParent) == &now.systems[static_cast<size_t>(oldParent - old.systems.data())], "getParentGroupSystem");
		}

		const std::string group = pick(NAMES);
		std::set<std::string> oldNames = oldGroupChildNames(old, group);
		std::set<std::string> nowNames;
		const auto addName = [](void* out, EsText name) noexcept
		{ static_cast<std::set<std::string>*>(out)->insert(text(name)); };
		es_system_group_child_names(&host, view(group), &nowNames, addName);
		check(oldNames == nowNames, "getGroupChildSystemNames");

		const auto* oldRandom = oldRandomSystem(old);
		void* nowRandom = es_system_random(&host);
		if (oldRandom == nullptr)
			check(nowRandom == nullptr, "getRandomSystem null");
		else
			check(nowRandom != nullptr && static_cast<OldSelectSystem*>(nowRandom) == &now.systems[static_cast<size_t>(oldRandom - old.systems.data())], "getRandomSystem");
		if (oldRandom != nullptr)
			check(context.calls.size() == 1, "getRandomSystem random calls");

		const std::string lookup = pick(NAMES);
		check((oldFindSystem(old, lookup) == nullptr) == (es_system_by_name(&host, view(lookup)) == nullptr), "getSystem null");
		if (const OldSelectSystem* found = oldFindSystem(old, lookup))
			check(es_system_by_name(&host, view(lookup)) == &now.systems[static_cast<size_t>(found - old.systems.data())], "getSystem");

		const auto* oldFirst = oldFirstVisible(old);
		void* nowFirst = es_system_first_visible(&host);
		if (oldFirst == nullptr)
			check(nowFirst == nullptr, "getFirstVisibleSystem null");
		else
			check(nowFirst != nullptr && static_cast<OldSelectSystem*>(nowFirst) == &now.systems[static_cast<size_t>(oldFirst - old.systems.data())], "getFirstVisibleSystem");

		check(!es_system_is_ungrouped(&host, nullptr), "isUngrouped null");
		check(!es_system_is_group_child(&host, nullptr), "isGroupChild null");
		check(!es_system_is_visible(&host, nullptr), "isVisible null");
		check(es_system_parent_group(&host, nullptr) == nullptr, "parentGroup null");

		// The favorites collection is always visible without asking for its count.
		OldSelectModel small;
		small.systems.push_back({ "favorites", true, false, false, false, false, true, false, "", 0 });
		small.systems.push_back({ "empty", false, false, true, false, true, true, false, "", 0 });
		small.uiFull = false;
		OldSelectModel smallNow = small;
		SelectionContext smallCtx{ &smallNow, {} };
		EsSystemSelectionHost smallHost = selectionHost(smallCtx);
		check(es_system_is_visible(&smallHost, &smallNow.systems[0]), "favorites visible");
		check(!es_system_is_visible(&smallHost, &smallNow.systems[1]), "empty hidden");
		smallNow.systems[1].hasEnv = false;
		smallNow.systems[1].group = "g";
		smallNow.settings["g.ungroup"] = true;
		check(smallNow.systems[1].name == "empty", "model");
	}
	// ================= Media paths =================

	enum : uint8_t
	{
		META_IMAGE = 5,
		META_VIDEO = 6,
		META_MARQUEE = 7,
		META_THUMBNAIL = 8,
		META_FANART = 26,
		META_TITLESHOT = 27,
		META_CARTRIDGE = 28,
		META_MAP = 29,
		META_MANUAL = 30,
		META_BOXART = 31,
		META_WHEEL = 32,
		META_MIX = 33,
		META_BOXBACK = 37,
		META_MAGAZINE = 38,
		META_BEZEL = 41,
		META_PARENT = 44,
		META_DEFAULT_VERSION = 45,
	};

	struct OldPathField
	{
		uint8_t id;
	};

	// The path fields of MetaDataList::getMDD(), in its order (the order of metadata::FIELDS).
	const OldPathField PATH_FIELDS[] = {
		{ META_IMAGE }, { META_VIDEO }, { META_MARQUEE }, { META_THUMBNAIL }, { META_FANART }, { META_TITLESHOT },
		{ META_MANUAL }, { META_MAGAZINE }, { META_MAP }, { META_BEZEL }, { META_CARTRIDGE }, { META_BOXART },
		{ META_BOXBACK }, { META_WHEEL }, { META_MIX }, { META_PARENT }, { META_DEFAULT_VERSION }
	};

	struct OldMediaSystem
	{
		bool imageViewer = false;
		bool hasEnv = true;
		std::string startPath;
	};

	struct OldMediaFile
	{
		uint8_t type = 1;
		std::string path;
		std::string systemName;
		std::string displayName;
		std::map<uint8_t, std::string> metadata;
		int source = -1;
		int system = -1;
		int parent = -1;
		std::vector<int> children;
	};

	struct OldMediaModel
	{
		bool localArt = false;
		bool drawsBooks = false;
		std::vector<OldMediaSystem> systems;
		std::vector<OldMediaFile> files;
		std::set<std::string> existing;
		std::set<std::string> resources;
	};

	std::string oldMeta(const OldMediaFile& file, uint8_t id)
	{
		auto it = file.metadata.find(id);
		return it != file.metadata.end() ? it->second : "";
	}

	void oldSetMeta(OldMediaFile& file, uint8_t id, const std::string& value)
	{
		file.metadata[id] = value;
	}

	int oldSourceIndex(const OldMediaModel& model, int file)
	{
		return model.files[file].source >= 0 ? model.files[file].source : file;
	}

	bool oldSourceImageViewer(const OldMediaModel& model, int file)
	{
		int source = oldSourceIndex(model, file);
		if (source < 0 || source >= static_cast<int>(model.files.size()))
			return false;
		int system = model.files[source].system;
		return system >= 0 && system < static_cast<int>(model.systems.size()) && model.systems[system].imageViewer;
	}

	int oldMediaParent(const OldMediaModel& model, int file)
	{
		if (model.files[file].type != 1)
			return -1;
		int source = oldSourceIndex(model, file);
		return model.files[source].parent;
	}

	bool oldExists(const OldMediaModel& model, const std::string& path)
	{
		return model.existing.find(path) != model.existing.end();
	}

	std::string oldFindLocalArt(const OldMediaModel& model, int file, const std::string& type)
	{
		if (!model.localArt)
			return "";
		const OldMediaFile& data = model.files[file];
		int system = data.system;
		if (system < 0 || system >= static_cast<int>(model.systems.size()) || !model.systems[system].hasEnv)
			return "";
		const std::vector<std::string> extensions = type == "video" ? std::vector<std::string>{ ".mp4" } : std::vector<std::string>{ ".png", ".jpg" };
		return old_medias::findLocalArt(model.systems[system].startPath, data.displayName, type, extensions, [&](const std::string& path)
		    { return oldExists(model, path); });
	}

	std::string oldViewedFile(const OldMediaModel& model, const std::string& path, bool isThumbnail)
	{
		const std::string shown = old_medias::viewedImage(path, model.drawsBooks);
		if (shown == path)
			return path;
		if (shown == ":/mp3.jpg" && isThumbnail)
			return path;
		if (model.resources.find(shown) == model.resources.end())
			return path;
		return shown;
	}

	std::string oldThumbnailPath(OldMediaModel& model, int file, bool fallbackWithImage);
	std::string oldImagePath(OldMediaModel& model, int file);
	std::string oldVideoPath(OldMediaModel& model, int file);

	std::string oldThumbnailPath(OldMediaModel& model, int file, bool fallbackWithImage)
	{
		std::string thumbnail = oldMeta(model.files[file], META_THUMBNAIL);
		if (thumbnail.empty())
		{
			thumbnail = oldFindLocalArt(model, file, "thumb");
			if (!thumbnail.empty())
				oldSetMeta(model.files[file], META_THUMBNAIL, thumbnail);
			if (fallbackWithImage)
			{
				if (thumbnail.empty())
					thumbnail = oldMeta(model.files[file], META_IMAGE);
				if (thumbnail.empty())
					thumbnail = oldFindLocalArt(model, file, "image");
				if (thumbnail.empty())
					thumbnail = oldFindLocalArt(model, file, "");
			}
			if (thumbnail.empty() && model.files[file].type == 1 && oldSourceImageViewer(model, file))
				thumbnail = oldViewedFile(model, model.files[file].path, true);
		}
		if (thumbnail.empty())
		{
			int parent = oldMediaParent(model, file);
			if (parent >= 0)
				return oldThumbnailPath(model, parent, fallbackWithImage);
		}
		return thumbnail;
	}

	std::string oldImagePath(OldMediaModel& model, int file)
	{
		std::string image = oldMeta(model.files[file], META_IMAGE);
		if (image.empty())
		{
			const OldMediaFile& data = model.files[file];
			if (old_medias::isOwnPicture(data.path, data.systemName))
				return data.path;
			image = oldFindLocalArt(model, file, "image");
			if (image.empty())
				image = oldFindLocalArt(model, file, "");
			if (!image.empty())
				oldSetMeta(model.files[file], META_IMAGE, image);
			if (image.empty() && oldSourceImageViewer(model, file))
			{
				if (data.type == 2 && !data.children.empty())
					return oldImagePath(model, data.children[0]);
				if (data.type == 1)
					image = oldViewedFile(model, data.path, false);
			}
		}
		if (image.empty())
		{
			int parent = oldMediaParent(model, file);
			if (parent >= 0)
				return oldImagePath(model, parent);
		}
		return image;
	}

	std::string oldVideoPath(OldMediaModel& model, int file)
	{
		std::string video = oldMeta(model.files[file], META_VIDEO);
		if (video.empty())
		{
			video = oldFindLocalArt(model, file, "video");
			if (!video.empty())
				oldSetMeta(model.files[file], META_VIDEO, video);
		}
		if (video.empty() && oldSourceImageViewer(model, file))
		{
			const OldMediaFile& data = model.files[file];
			if (data.type == 2 && !data.children.empty())
				return oldVideoPath(model, data.children[0]);
			else if (data.type == 1)
			{
				if (es_path_media(view(data.path)) == ES_MEDIA_VIDEO)
					return data.path;
				if (es_path_media(view(data.path)) == ES_MEDIA_AUDIO)
					return data.path;
			}
		}
		if (video.empty())
		{
			int parent = oldMediaParent(model, file);
			if (parent >= 0)
				return oldVideoPath(model, parent);
		}
		return video;
	}

	std::string oldMarqueePath(OldMediaModel& model, int file)
	{
		std::string marquee = oldMeta(model.files[file], META_MARQUEE);
		if (marquee.empty())
		{
			marquee = oldFindLocalArt(model, file, "marquee");
			if (!marquee.empty())
				oldSetMeta(model.files[file], META_MARQUEE, marquee);
		}
		if (marquee.empty())
		{
			int parent = oldMediaParent(model, file);
			if (parent >= 0)
				return oldMarqueePath(model, parent);
		}
		return marquee;
	}

	bool oldHasAnyMedia(OldMediaModel& model, int file)
	{
		if (oldExists(model, oldImagePath(model, file)) || oldExists(model, oldThumbnailPath(model, file, false)) || oldExists(model, oldVideoPath(model, file)))
			return true;
		std::vector<std::string> others;
		for (const OldPathField& field : PATH_FIELDS)
		{
			if (field.id == META_PARENT || field.id == META_DEFAULT_VERSION || field.id == META_IMAGE || field.id == META_THUMBNAIL)
				continue;
			std::string path = oldMeta(model.files[file], field.id);
			if (path.empty())
				continue;
			if (field.id != META_MANUAL && field.id != META_MAGAZINE)
				others.push_back(path);
			else if (oldExists(model, path))
				return true;
		}
		return old_medias::hasOtherMedia(others, [&](const std::string& path)
		    { return oldExists(model, path); });
	}

	std::vector<std::string> oldGetFileMedias(const OldMediaModel& model, int file)
	{
		std::vector<std::string> files;
		for (const OldPathField& field : PATH_FIELDS)
			if (field.id != META_VIDEO && field.id != META_MANUAL && field.id != META_MAGAZINE)
				files.push_back(oldMeta(model.files[file], field.id));
		return old_medias::getFileMedias(files, [&](const std::string& path)
		    { return oldExists(model, path); });
	}

	struct MediaContext
	{
		OldMediaModel* model = nullptr;
	};

	EsGameMediaPathsHost mediaBaseHost();

	EsGameMediaPathsHost mediaHost(MediaContext& context)
	{
		EsGameMediaPathsHost host = mediaBaseHost();
		host.context = &context;
		return host;
	}

	EsGameMediaPathsHost mediaBaseHost()
	{
		static const EsGameMediaPathsHost host = {
			nullptr,
			[](void* context) noexcept
			{ return static_cast<MediaContext*>(context)->model->localArt; },
			[](void* context, void* file, uint8_t id, void* out, EsAppend append) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    if (data == nullptr || static_cast<MediaContext*>(context)->model == nullptr)
				    return;
			    const std::string value = oldMeta(*data, id);
			    append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
			},
			[](void*, void* file, uint8_t id, EsText value) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    if (data != nullptr)
				    oldSetMeta(*data, id, text(value));
			},
			[](void*, void* file, void* out, EsAppend append) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    if (data != nullptr)
				    append(out, reinterpret_cast<const uint8_t*>(data->displayName.data()), data->displayName.size());
			},
			[](void* context, void* file, void* out, EsAppend append) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    OldMediaModel* model = static_cast<MediaContext*>(context)->model;
			    if (data == nullptr || data->system < 0 || data->system >= static_cast<int>(model->systems.size()) || !model->systems[data->system].hasEnv)
				    return false;
			    const std::string& value = model->systems[data->system].startPath;
			    append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
			    return true;
			},
			[](void* context, EsText path) noexcept
			{ return oldExists(*static_cast<MediaContext*>(context)->model, text(path)); },
			[](void*, void* file) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    return data != nullptr ? data->type : uint8_t(0);
			},
			[](void*, void* file, void* out, EsAppend append) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    if (data != nullptr)
				    append(out, reinterpret_cast<const uint8_t*>(data->path.data()), data->path.size());
			},
			[](void*, void* file, void* out, EsAppend append) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    if (data != nullptr)
				    append(out, reinterpret_cast<const uint8_t*>(data->systemName.data()), data->systemName.size());
			},
			[](void* context, void* file) noexcept -> void*
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    OldMediaModel* model = static_cast<MediaContext*>(context)->model;
			    return data != nullptr && data->system >= 0 && data->system < static_cast<int>(model->systems.size()) ? &model->systems[data->system] : nullptr;
			},
			[](void*, void* system) noexcept
			{ return system != nullptr && static_cast<OldMediaSystem*>(system)->imageViewer; },
			[](void*, void* folder) noexcept
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(folder);
			    return data != nullptr ? data->children.size() : size_t(0);
			},
			[](void* context, void* folder) noexcept -> void*
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(folder);
			    OldMediaModel* model = static_cast<MediaContext*>(context)->model;
			    if (data == nullptr || data->children.empty())
				    return nullptr;
			    int child = data->children[0];
			    return child >= 0 && child < static_cast<int>(model->files.size()) ? &model->files[child] : nullptr;
			},
			[](void* context, void* file) noexcept -> void*
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    OldMediaModel* model = static_cast<MediaContext*>(context)->model;
			    if (data == nullptr)
				    return nullptr;
			    return data->source >= 0 && data->source < static_cast<int>(model->files.size()) ? &model->files[data->source] : file;
			},
			[](void* context, void* file) noexcept -> void*
			{
			    OldMediaFile* data = static_cast<OldMediaFile*>(file);
			    OldMediaModel* model = static_cast<MediaContext*>(context)->model;
			    return data != nullptr && data->parent >= 0 && data->parent < static_cast<int>(model->files.size()) ? &model->files[data->parent] : nullptr;
			},
			[](void* context) noexcept
			{ return static_cast<MediaContext*>(context)->model->drawsBooks; },
			[](void* context, EsText picture) noexcept
			{ return static_cast<MediaContext*>(context)->model->resources.find(text(picture)) != static_cast<MediaContext*>(context)->model->resources.end(); },
		};
		return host;
	}

	std::vector<std::string> mediaNames()
	{
		return { "A game", "Game", "a.b", "", "x-video", "été", "a\0b", "\xffname" };
	}

	std::vector<std::string> mediaKinds()
	{
		return { "", "image", "thumb", "marquee", "video" };
	}

	std::string randomPath()
	{
		static const std::vector<std::string> folders = { "/r", "/roms", "/été", "/r/a b", "" };
		static const std::vector<std::string> names = { "a", "game", "x\0y", "\xff", "été", "" };
		static const std::vector<std::string> extensions = { ".png", ".PNG", ".jpg", ".mp4", ".mp3", ".ogg", ".pdf", ".p8", ".zip", "", ".", ".p8.png" };
		std::string path = pick(folders);
		path += "/";
		path += pick(names);
		path += pick(extensions);
		return path;
	}

	OldMediaModel randomMediaModel()
	{
		OldMediaModel model;
		model.localArt = below(2) == 0;
		model.drawsBooks = below(2) == 0;
		const size_t systemCount = 1 + below(2);
		for (size_t i = 0; i < systemCount; ++i)
		{
			OldMediaSystem system;
			system.imageViewer = below(2) == 0;
			system.hasEnv = below(5) != 0;
			system.startPath = pick({ "/r", "/roms", "/été", "" });
			model.systems.push_back(system);
		}

		const size_t count = 1 + below(5);
		model.files.resize(count);
		for (size_t i = 0; i < count; ++i)
		{
			OldMediaFile& file = model.files[i];
			file.type = below(7) == 0 ? 2 : (below(11) == 0 ? 3 : 1);
			file.path = randomPath();
			file.systemName = pick({ "snes", "pico8", "nes", "été", "a\0b" });
			file.displayName = pick(mediaNames());
			file.system = below(7) == 0 ? -1 : static_cast<int>(below(systemCount));
			file.source = -1;   // a collection proxy is tested separately to keep the parent chains acyclic
			file.parent = -1;
			for (const OldPathField& field : PATH_FIELDS)
				if (below(4) == 0)
					file.metadata[field.id] = below(4) == 0 ? pick(mediaNames()) : randomPath();
		}
		// Parents are games at a higher index (acyclic), and folders can show a game too.
		for (size_t i = 0; i < count; ++i)
		{
			if (model.files[i].type != 1 || below(3) != 0)
				continue;
			std::vector<int> candidates;
			for (size_t j = i + 1; j < count; ++j)
				if (model.files[j].type == 1)
					candidates.push_back(static_cast<int>(j));
			if (candidates.empty())
				continue;
			int parent = candidates[below(candidates.size())];
			model.files[i].parent = parent;
			model.files[static_cast<size_t>(parent)].children.push_back(static_cast<int>(i));
		}
		for (size_t i = 0; i < count; ++i)
			if (model.files[i].type == 2 && below(2) == 0)
				for (size_t j = 0; j < count; ++j)
					if (model.files[j].type == 1 && below(4) == 0)
						model.files[i].children.push_back(static_cast<int>(j));

		// Some of the files that the rules ask for are there, in the synthetic disk and resources.
		for (size_t i = 0; i < count; ++i)
		{
			const OldMediaFile& file = model.files[i];
			for (int s = 0; s < static_cast<int>(systemCount); ++s)
			{
				const std::string& start = model.systems[s].startPath;
				for (const std::string& kind : mediaKinds())
				{
					for (const std::string& extension : kind == "video" ? std::vector<std::string>{ ".mp4" } : std::vector<std::string>{ ".png", ".jpg" })
					{
						std::string path = start + "/images/" + file.displayName + (kind.empty() ? "" : "-" + kind) + extension;
						if (below(4) == 0)
							model.existing.insert(path);
						if (kind == "video")
						{
							if (below(4) == 0)
								model.existing.insert(start + "/videos/" + file.displayName + "-video" + extension);
							if (below(4) == 0)
								model.existing.insert(start + "/videos/" + file.displayName + extension);
						}
					}
				}
			}
			for (const auto& media : file.metadata)
				if (below(3) == 0)
					model.existing.insert(media.second);
		}
		if (below(2) == 0)
			model.resources.insert(":/pdf.jpg");
		if (below(2) == 0)
			model.resources.insert(":/mp3.jpg");
		return model;
	}

	bool sameMetadata(const OldMediaModel& old, const OldMediaModel& now)
	{
		if (old.files.size() != now.files.size())
			return false;
		for (size_t i = 0; i < old.files.size(); ++i)
			if (old.files[i].metadata != now.files[i].metadata)
				return false;
		return true;
	}

	void compareMedia()
	{
		OldMediaModel old = randomMediaModel();
		OldMediaModel now = old;
		MediaContext context{ &now };
		EsGameMediaPathsHost host = mediaHost(context);

		const std::vector<std::string> viewedPaths = { "a.pdf", "A.PDF", "a.mp3", "a.ogg", "a.png", "/r/book.pdf", "/r/song.flac", "a\0b.mp3", "\xff.pdf" };
		for (const std::string& path : viewedPaths)
			for (bool thumbnail : { false, true })
			{
				std::string out;
				es_game_viewed_file(&host, view(path), thumbnail, &out, append);
				check(out == oldViewedFile(old, path, thumbnail), "viewedFile", path);
			}

		for (size_t f = 0; f < old.files.size(); ++f)
		{
			for (const std::string& kind : mediaKinds())
			{
				std::string out;
				es_game_local_art(&host, &now.files[f], view(kind), &out, append);
				check(out == oldFindLocalArt(old, static_cast<int>(f), kind), "findLocalArt");
			}

			std::string out;
			es_game_image_path(&host, &now.files[f], &out, append);
			check(out == oldImagePath(old, static_cast<int>(f)), "getImagePath", old.files[f].path);
			check(sameMetadata(old, now), "getImagePath metadata");

			for (bool fallback : { false, true })
			{
				std::string thumbnail;
				es_game_thumbnail_path(&host, &now.files[f], fallback, &thumbnail, append);
				check(thumbnail == oldThumbnailPath(old, static_cast<int>(f), fallback), "getThumbnailPath", old.files[f].path);
				check(sameMetadata(old, now), "getThumbnailPath metadata");
			}

			std::string video;
			es_game_video_path(&host, &now.files[f], &video, append);
			check(video == oldVideoPath(old, static_cast<int>(f)), "getVideoPath", old.files[f].path);
			check(sameMetadata(old, now), "getVideoPath metadata");

			std::string marquee;
			es_game_marquee_path(&host, &now.files[f], &marquee, append);
			check(marquee == oldMarqueePath(old, static_cast<int>(f)), "getMarqueePath", old.files[f].path);
			check(sameMetadata(old, now), "getMarqueePath metadata");

			check(es_game_has_any_media(&host, &now.files[f]) == oldHasAnyMedia(old, static_cast<int>(f)), "hasAnyMedia", old.files[f].path);
			check(sameMetadata(old, now), "hasAnyMedia metadata");

			std::vector<std::string> nowMedias;
			es_game_file_medias(&host, &now.files[f], &nowMedias, addItem);
			check(nowMedias == oldGetFileMedias(old, static_cast<int>(f)), "getFileMedias", old.files[f].path);
		}

		// Null handles and null environments are guarded.
		std::string out;
		es_game_image_path(&host, nullptr, &out, append);
		check(out.empty(), "image null");
		es_game_thumbnail_path(&host, nullptr, true, &out, append);
		check(out.empty(), "thumbnail null");
		es_game_video_path(&host, nullptr, &out, append);
		check(out.empty(), "video null");
		es_game_marquee_path(&host, nullptr, &out, append);
		check(out.empty(), "marquee null");
		es_game_local_art(&host, nullptr, view(""), &out, append);
		check(out.empty(), "local art null");
		check(!es_game_has_any_media(&host, nullptr), "hasAnyMedia null");
		std::vector<std::string> none;
		es_game_file_medias(&host, nullptr, &none, addItem);
		check(none.empty(), "file medias null");
	}

	void compareMediaProxy()
	{
		OldMediaModel old;
		old.systems.push_back({ false, true, "/r" });
		old.files.resize(3);
		old.files[0].type = 1;
		old.files[0].path = "/coll/entry.zip";
		old.files[0].system = 0;
		old.files[0].source = 1;
		old.files[1].type = 1;
		old.files[1].path = "/r/base.zip";
		old.files[1].system = 0;
		old.files[1].parent = 2;
		old.files[1].metadata[META_THUMBNAIL] = "/r/thumb.png";
		old.files[2].type = 1;
		old.files[2].path = "/r/top.zip";
		old.files[2].system = 0;
		old.files[2].metadata[META_IMAGE] = "/r/top.png";
		old.files[2].metadata[META_VIDEO] = "/r/top.mp4";
		old.files[2].metadata[META_MARQUEE] = "/r/top-marquee.png";
		old.existing.insert("/r/top.png");
		old.existing.insert("/r/top.mp4");
		old.existing.insert("/r/thumb.png");
		OldMediaModel now = old;
		MediaContext context{ &now };
		EsGameMediaPathsHost host = mediaHost(context);
		std::string out;
		es_game_image_path(&host, &now.files[0], &out, append);
		check(out == "/r/top.png" && out == oldImagePath(old, 0), "proxy image");
		out.clear();
		const std::string oldThumb = oldThumbnailPath(old, 0, true);
		es_game_thumbnail_path(&host, &now.files[0], true, &out, append);
		check(out == oldThumb, "proxy thumbnail");
		out.clear();
		const std::string oldVideo = oldVideoPath(old, 0);
		es_game_video_path(&host, &now.files[0], &out, append);
		check(out == oldVideo, "proxy video");
		out.clear();
		const std::string oldMarquee = oldMarqueePath(old, 0);
		es_game_marquee_path(&host, &now.files[0], &out, append);
		check(out == oldMarquee, "proxy marquee");
		check(es_game_has_any_media(&host, &now.files[0]) == oldHasAnyMedia(old, 0), "proxy hasAnyMedia");
		check(sameMetadata(old, now), "proxy metadata");
	}

	struct MediaNullEnv
	{
		OldMediaFile file;
		OldMediaSystem system;
		OldMediaModel model;
	};

	void compareMediaNullEnv()
	{
		MediaNullEnv data;
		data.model.localArt = true;
		data.model.systems.push_back(data.system);
		data.model.files.push_back(data.file);
		data.model.files[0].system = 0;
		data.model.files[0].displayName = "A game";
		data.model.systems[0].hasEnv = false;
		MediaContext context{ &data.model };
		EsGameMediaPathsHost host = mediaHost(context);
		std::string out;
		es_game_local_art(&host, &data.model.files[0], view("image"), &out, append);
		check(out.empty(), "local art null env");
		es_game_image_path(&host, &data.model.files[0], &out, append);
		check(out.empty(), "image null env");
	}
}   // namespace

int main()
{
	constexpr int ROUNDS = 400;
	for (int round = 0; round < ROUNDS; ++round)
	{
		compareFeatures();
		compareSelection();
		compareMedia();
		compareMediaProxy();
		compareMediaNullEnv();
	}
	printf("%d rounds of features, selection and media, %zu different\n", ROUNDS, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
