// Checks the feature checks and the system selection of Rust against the C++ code they
// replaced (written as synthetic models here). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_system_feature_checks.h"
#include "es_rust_system_selection.h"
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
}   // namespace

int main()
{
	constexpr int ROUNDS = 400;
	for (int round = 0; round < ROUNDS; ++round)
	{
		compareFeatures();
		compareSelection();
	}
	printf("%d rounds of features and selection, %zu different\n", ROUNDS, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
