// Asks the Rust code and the C++ code that it replaced (reference/OldSystemDataProperties.h) the
// properties of the same made-up systems, then compares their values and the calls they made.

#include "es_rust_system_data_properties.h"
#include "reference/OldSystemDataProperties.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	using Kind = old_system_properties::BindableProperty;

	struct FakeModel;

	struct FakeThemeElement
	{
		FakeModel* model = nullptr;
		bool hasPath = false;
		std::string path;

		void note(const std::string& event) const;
		bool has(const std::string& key) const;
		std::string getString(const std::string& key) const;

		template <typename T>
		T get(const std::string& key) const
		{
			const std::string value = getString(key);
			if constexpr (std::is_same_v<T, std::string>)
				return value;
			else
				return T{};
		}
	};

	struct FakeTheme
	{
		FakeModel* model = nullptr;
		bool hasLogoElement = false;
		FakeThemeElement logoElement;

		const FakeThemeElement* getElement(const std::string& view, const std::string& element, const std::string& type) const;
	};

	struct FakeFilterIndex
	{
		FakeModel* model = nullptr;
		bool filtered = false;
		std::string label;

		bool isFiltered() const;
		std::string getDisplayLabel(bool includeText) const;
	};

	struct FakeFolder
	{
		FakeModel* model = nullptr;
		size_t childCount = 0;

		size_t getChildCount() const;
	};

	struct FakeCountInfo
	{
		int32_t visibleGames = 0;
		int32_t totalGames = 0;
		int32_t playCount = 0;
		int32_t favoriteCount = 0;
		int32_t hiddenCount = 0;
		int32_t gamesPlayed = 0;
		int64_t playTime = 0;
		std::string mostPlayed;
		std::string lastPlayedDate;
	};

	struct FakeMetadata
	{
		std::string name;
		std::string fullName;
		std::string themeFolder;
		std::string manufacturer;
		int32_t releaseYear = 0;
		std::string hardwareType;
	};

	struct FakeEnvironment
	{
		std::string mLaunchCommand;
		std::string mGroup;
	};

	struct FakeRandom : old_system_properties::Bindable
	{
		size_t place = 0;
	};

	struct FakeSystem : old_system_properties::Bindable
	{
		FakeModel* model = nullptr;
		size_t place = 0;

		FakeMetadata metadata;
		FakeEnvironment env;
		std::map<std::string, bool> settings;

		bool collection = false;
		bool showCheevosIcon = false;
		bool showFavoritesIcon = false;
		bool showParentFolder = false;
		bool keyboardMapping = false;
		bool cheevosSupported = false;
		bool netplaySupported = false;
		int32_t showFlags = 0;

		bool hasTheme = false;
		FakeTheme theme;
		bool hasFilterIndex = false;
		FakeFilterIndex filterIndex;
		FakeFolder rootFolder;
		bool hasCountInfo = false;
		FakeCountInfo countInfo;

		FakeRandom* mBindableRandom = nullptr;

		const std::string& getName() const
		{
			return metadata.name;
		}
		const std::string& getFullName() const
		{
			return metadata.fullName;
		}
		const std::string& getThemeFolder() const
		{
			return metadata.themeFolder;
		}
		const FakeMetadata& getSystemMetadata() const
		{
			return metadata;
		}
		FakeEnvironment* getSystemEnvData()
		{
			return &env;
		}
		FakeTheme* getTheme() const;
		bool isCollection() const;
		bool getBoolSetting(const std::string& settingName) const;
		bool getShowCheevosIcon() const;
		int32_t getShowFlags() const;
		bool getShowFavoritesIcon() const;
		bool getShowParentFolder() const;
		bool hasKeyboardMapping() const;
		bool isCheevosSupported() const;
		bool isNetplaySupported() const;
		FakeFilterIndex* getIndex(bool createIndex) const;
		FakeCountInfo* getGameCountInfo() const;
		bool isCustomCollectionsBundle() const;
		FakeFolder* getRootFolder() const;
		std::unordered_set<std::string> getGroupChildSystemNames(const std::string& groupName) const;
		FakeRandom* createRandom();
		int64_t toTime(const std::string& value) const;
		std::string formatLocalDate(int64_t time) const;
	};

	int64_t fakeToTime(const std::string& value)
	{
		if (value.empty() || value == "0" || value == "bad" || value == "not-a-date-time" || value == "00000000T000000")
			return 0;

		uint64_t hash = 1469598103934665603ull;
		for (unsigned char byte : value)
			hash = (hash ^ byte) * 1099511628211ull;
		return static_cast<int64_t>(hash % 2000000000ull + 1);
	}

	struct FakeModel
	{
		std::vector<FakeSystem> systems;
		std::vector<std::unique_ptr<FakeRandom>> randoms;
		std::vector<std::string> log;
		size_t bundlePlace = static_cast<size_t>(-1);

		FakeModel() = default;
		FakeModel(const FakeModel& other)
		    : systems(other.systems), bundlePlace(other.bundlePlace)
		{
			for (FakeSystem& system : systems)
				system.mBindableRandom = nullptr;
			wire();
		}
		FakeModel& operator=(const FakeModel&) = delete;

		void wire()
		{
			for (size_t i = 0; i < systems.size(); i++)
			{
				FakeSystem& system = systems[i];
				system.model = this;
				system.place = i;
				system.theme.model = this;
				system.theme.logoElement.model = this;
				system.filterIndex.model = this;
				system.rootFolder.model = this;
			}
		}

		void note(const std::string& event)
		{
			log.push_back(event);
		}

		FakeRandom* newRandom(FakeSystem* system)
		{
			randoms.push_back(std::make_unique<FakeRandom>());
			randoms.back()->place = system->place;
			return randoms.back().get();
		}

		int64_t toTime(const std::string& value)
		{
			note("toTime:" + value);
			return fakeToTime(value);
		}

		std::string formatLocalDate(int64_t time)
		{
			note("formatLocalDate:" + std::to_string(time));
			return "date:" + std::to_string(time);
		}
	};

	void FakeThemeElement::note(const std::string& event) const
	{
		model->note(event);
	}

	bool FakeThemeElement::has(const std::string& key) const
	{
		note("has:" + key);
		return hasPath && key == "path";
	}

	std::string FakeThemeElement::getString(const std::string& key) const
	{
		note("get:" + key);
		return path;
	}

	const FakeThemeElement* FakeTheme::getElement(const std::string& viewName, const std::string& element, const std::string& type) const
	{
		model->note("getElement:" + viewName + ":" + element + ":" + type);
		return hasLogoElement ? &logoElement : nullptr;
	}

	bool FakeFilterIndex::isFiltered() const
	{
		model->note("isFiltered");
		return filtered;
	}

	std::string FakeFilterIndex::getDisplayLabel(bool includeText) const
	{
		model->note(std::string("getDisplayLabel:") + (includeText ? "1" : "0"));
		return label;
	}

	size_t FakeFolder::getChildCount() const
	{
		model->note("getChildCount");
		return childCount;
	}

	FakeTheme* FakeSystem::getTheme() const
	{
		model->note("getTheme");
		return hasTheme ? const_cast<FakeTheme*>(&theme) : nullptr;
	}

	bool FakeSystem::isCollection() const
	{
		model->note("isCollection");
		return collection;
	}

	bool FakeSystem::getBoolSetting(const std::string& settingName) const
	{
		model->note("getBoolSetting:" + settingName);
		auto it = settings.find(settingName);
		return it != settings.cend() && it->second;
	}

	bool FakeSystem::getShowCheevosIcon() const
	{
		model->note("getShowCheevosIcon");
		return showCheevosIcon;
	}

	int32_t FakeSystem::getShowFlags() const
	{
		model->note("getShowFlags");
		return showFlags;
	}

	bool FakeSystem::getShowFavoritesIcon() const
	{
		model->note("getShowFavoritesIcon");
		return showFavoritesIcon;
	}

	bool FakeSystem::getShowParentFolder() const
	{
		model->note("getShowParentFolder");
		return showParentFolder;
	}

	bool FakeSystem::hasKeyboardMapping() const
	{
		model->note("hasKeyboardMapping");
		return keyboardMapping;
	}

	bool FakeSystem::isCheevosSupported() const
	{
		model->note("isCheevosSupported");
		return cheevosSupported;
	}

	bool FakeSystem::isNetplaySupported() const
	{
		model->note("isNetplaySupported");
		return netplaySupported;
	}

	FakeFilterIndex* FakeSystem::getIndex(bool createIndex) const
	{
		model->note(std::string("getIndex:") + (createIndex ? "1" : "0"));
		return hasFilterIndex ? const_cast<FakeFilterIndex*>(&filterIndex) : nullptr;
	}

	FakeCountInfo* FakeSystem::getGameCountInfo() const
	{
		model->note("getGameCountInfo");
		return hasCountInfo ? const_cast<FakeCountInfo*>(&countInfo) : nullptr;
	}

	bool FakeSystem::isCustomCollectionsBundle() const
	{
		model->note("isCustomCollectionsBundle");
		return model->bundlePlace == place;
	}

	FakeFolder* FakeSystem::getRootFolder() const
	{
		model->note("getRootFolder");
		return const_cast<FakeFolder*>(&rootFolder);
	}

	std::unordered_set<std::string> FakeSystem::getGroupChildSystemNames(const std::string& groupName) const
	{
		model->note("getGroupChildSystemNames:" + groupName);
		std::unordered_set<std::string> names;
		for (const FakeSystem& system : model->systems)
			if (system.env.mGroup == groupName)
				names.insert(system.metadata.name);
		return names;
	}

	FakeRandom* FakeSystem::createRandom()
	{
		model->note("createRandom");
		return model->newRandom(this);
	}

	int64_t FakeSystem::toTime(const std::string& value) const
	{
		return model->toTime(value);
	}

	std::string FakeSystem::formatLocalDate(int64_t time) const
	{
		return model->formatLocalDate(time);
	}

	size_t below(size_t count)
	{
		static std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced
		return generator() % count;
	}

	const std::vector<std::string>& pieces()
	{
		static const std::vector<std::string> values = {
			"",
			"a",
			"system",
			"Game",
			" ",
			"(",
			")",
			".",
			"/",
			"\\",
			"é",
			"ドラゴン",
			"\xFF",
			"\xC3\x28",
			"\x80\xFF",
			std::string("a\0b", 3),
			"0",
			"1",
			"2",
			"3",
			"7",
			"10",
			"2024",
			"-1",
			"1990",
			"20240102T030405",
			"20231231T235959",
			"bad",
			"not-a-date-time",
			"00000000T000000",
			"null",
		};
		return values;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	std::string randomText(size_t most = 4)
	{
		const auto& from = pieces();
		std::string value;
		for (size_t count = below(most + 1); count > 0; --count)
			value += pick(from);
		return value;
	}

	const std::vector<std::string>& propertyNames()
	{
		static const std::vector<std::string> names = {
			"name",
			"fullName",
			"manufacturer",
			"theme",
			"releaseYear",
			"hardwareType",
			"command",
			"group",
			"collection",
			"showManual",
			"showSaveStates",
			"showCheevos",
			"showFlags",
			"showFavorites",
			"showGun",
			"showWheel",
			"showTrackball",
			"showSpinner",
			"showParentFolder",
			"hasKeyboardMapping",
			"isCheevosSupported",
			"isNetplaySupported",
			"hasfilter",
			"filter",
			"ascollection",
			"asCollection",
			"random",
			"image",
			"logo",
			"subSystems",
			"total",
			"played",
			"favorites",
			"hidden",
			"gamesPlayed",
			"mostPlayed",
			"gameTime",
			"lastPlayedDate",
			"lastPlayedDateTime",
			"Name",
			"FULLNAME",
			"ReleaseYear",
			"showflags",
			"Collection",
			"ASCollection",
			"AsCollection",
			"Random",
			"Image",
			"Logo",
			"Subsystems",
			"Total",
			"Played",
			"Favorites",
			"Hidden",
			"GamesPlayed",
			"MostPlayed",
			"GameTime",
			"LastPlayedDate",
			"LastPlayedDateTime",
			"hasFilter",
			"Filter",
			"",
			"name ",
			" name",
			std::string("name\0x", 6),
			std::string("\xFF", 1),
			std::string("\0", 1),
			std::string("ascollection\0", 13),
			std::string("random\xFF", 7),
		};
		return names;
	}

	void generateModel(FakeModel& model)
	{
		model.bundlePlace = static_cast<size_t>(-1);
		const size_t systemCount = 1 + below(4);
		model.systems.resize(systemCount);
		model.wire();

		static const std::vector<std::string> settingNames = {
			"ShowManualIcon",
			"ShowSaveStates",
			"ShowCheevosIcon",
			"ShowGunIconOnGames",
			"ShowWheelIconOnGames",
			"ShowTrackballIconOnGames",
			"ShowSpinnerIconOnGames",
		};

		for (size_t i = 0; i < systemCount; i++)
		{
			FakeSystem& system = model.systems[i];
			system.metadata.name = randomText(3);
			system.metadata.fullName = randomText();
			system.metadata.themeFolder = randomText();
			system.metadata.manufacturer = randomText();
			const std::vector<int32_t> years = { -5, 0, 1, 1985, 1990, 2024, 2147483647 };
			system.metadata.releaseYear = years[below(years.size())];
			system.metadata.hardwareType = below(4) == 0 ? std::string() : randomText();
			system.env.mLaunchCommand = randomText();
			system.env.mGroup = randomText();
			system.collection = below(2) == 0;
			system.showCheevosIcon = below(2) == 0;
			system.showFavoritesIcon = below(2) == 0;
			system.showParentFolder = below(2) == 0;
			system.keyboardMapping = below(2) == 0;
			system.cheevosSupported = below(2) == 0;
			system.netplaySupported = below(2) == 0;
			const std::vector<int32_t> flags = { -1, 0, 1, 2, 7 };
			system.showFlags = flags[below(flags.size())];

			for (const std::string& setting : settingNames)
				if (below(4) != 0)
					system.settings[setting] = below(2) == 0;

			const size_t themeChoice = below(4);
			system.hasTheme = themeChoice != 0;
			system.theme.hasLogoElement = themeChoice >= 2;
			system.theme.logoElement.hasPath = themeChoice == 3;
			if (themeChoice == 3)
				system.theme.logoElement.path = below(5) == 0 ? std::string() : randomText();

			system.hasFilterIndex = below(3) != 0;
			system.filterIndex.filtered = below(2) == 0;
			system.filterIndex.label = randomText();

			system.rootFolder.childCount = below(8);

			system.hasCountInfo = below(4) != 0;
			system.countInfo.visibleGames = static_cast<int32_t>(below(12));
			system.countInfo.totalGames = below(2) == 0 ? system.countInfo.visibleGames : static_cast<int32_t>(below(20));
			system.countInfo.playCount = static_cast<int32_t>(below(50));
			system.countInfo.favoriteCount = static_cast<int32_t>(below(20));
			system.countInfo.hiddenCount = static_cast<int32_t>(below(20));
			system.countInfo.gamesPlayed = static_cast<int32_t>(below(20));
			const std::vector<int64_t> times = { 0, -1, 1, 59, 60, 3599, 3600, 86399, 86400, 90061 };
			system.countInfo.playTime = times[below(times.size())];
			system.countInfo.mostPlayed = randomText();
			const std::vector<std::string> dates = {
				"",
				"0",
				"bad",
				"not-a-date-time",
				"00000000T000000",
				"20240102T030405",
				"20231231T235959",
				randomText(),
			};
			system.countInfo.lastPlayedDate = dates[below(dates.size())];
		}

		// Some groups have children, and some systems are the bundle that holds them all.
		for (size_t i = 0; i < systemCount; i++)
			if (below(2) == 0)
				model.systems[i].env.mGroup = model.systems[below(systemCount)].metadata.name;
		if (below(3) == 0)
			model.bundlePlace = below(systemCount);
	}

	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	FakeSystem* asSystem(void* system)
	{
		return static_cast<FakeSystem*>(system);
	}

	void hostName(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getName(), out, append);
	}

	void hostFullName(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getFullName(), out, append);
	}

	void hostManufacturer(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getSystemMetadata().manufacturer, out, append);
	}

	void hostThemeFolder(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getThemeFolder(), out, append);
	}

	int32_t hostReleaseYear(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? data->getSystemMetadata().releaseYear : 0;
	}

	void hostHardwareType(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getSystemMetadata().hardwareType, out, append);
	}

	void hostLaunchCommand(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getSystemEnvData()->mLaunchCommand, out, append);
	}

	void hostGroup(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data != nullptr)
			give(data->getSystemEnvData()->mGroup, out, append);
	}

	bool hostFlag(void*, void* system, uint8_t flag)
	{
		FakeSystem* data = asSystem(system);
		if (data == nullptr)
			return false;

		switch (flag)
		{
		case ES_SYSTEM_FLAG_COLLECTION:
			return data->isCollection();
		case ES_SYSTEM_FLAG_SHOW_CHEEVOS_ICON:
			return data->getShowCheevosIcon();
		case ES_SYSTEM_FLAG_SHOW_FAVORITES_ICON:
			return data->getShowFavoritesIcon();
		case ES_SYSTEM_FLAG_SHOW_PARENT_FOLDER:
			return data->getShowParentFolder();
		case ES_SYSTEM_FLAG_KEYBOARD_MAPPING:
			return data->hasKeyboardMapping();
		case ES_SYSTEM_FLAG_CHEEVOS_SUPPORTED:
			return data->isCheevosSupported();
		case ES_SYSTEM_FLAG_NETPLAY_SUPPORTED:
			return data->isNetplaySupported();
		default:
			return false;
		}
	}

	bool hostBoolSetting(void*, void* system, EsText name)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr && data->getBoolSetting(text(name));
	}

	int32_t hostShowFlags(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? data->getShowFlags() : 0;
	}

	uint8_t hostThemeLogo(void*, void* system, void* out, EsAppend append)
	{
		FakeSystem* data = asSystem(system);
		if (data == nullptr)
			return ES_SYSTEM_THEME_LOGO_NONE;

		FakeTheme* theme = data->getTheme();
		if (theme == nullptr)
			return ES_SYSTEM_THEME_LOGO_NONE;

		const FakeThemeElement* logo = theme->getElement("system", "logo", "image");
		if (logo != nullptr && logo->has("path"))
		{
			give(logo->get<std::string>("path"), out, append);
			return ES_SYSTEM_THEME_LOGO_PATH;
		}
		return ES_SYSTEM_THEME_LOGO_MISSING;
	}

	void* hostFilterIndex(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? data->getIndex(false) : nullptr;
	}

	bool hostFilterFiltered(void*, void* index)
	{
		FakeFilterIndex* filter = static_cast<FakeFilterIndex*>(index);
		return filter != nullptr && filter->isFiltered();
	}

	void hostFilterLabel(void*, void* index, void* out, EsAppend append)
	{
		FakeFilterIndex* filter = static_cast<FakeFilterIndex*>(index);
		if (filter != nullptr)
			give(filter->getDisplayLabel(true), out, append);
	}

	bool hostIsCollectionsBundle(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr && data->isCustomCollectionsBundle();
	}

	int32_t hostRootChildCount(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		FakeFolder* root = data != nullptr ? data->getRootFolder() : nullptr;
		return root != nullptr ? static_cast<int32_t>(root->getChildCount()) : 0;
	}

	size_t hostGroupChildCount(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? data->getGroupChildSystemNames(data->getName()).size() : 0;
	}

	void* hostGameCountInfo(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? data->getGameCountInfo() : nullptr;
	}

	int32_t hostCountInfoNumber(void*, void* info, uint8_t field)
	{
		FakeCountInfo* count = static_cast<FakeCountInfo*>(info);
		if (count == nullptr)
			return 0;

		switch (field)
		{
		case ES_SYSTEM_COUNT_VISIBLE_GAMES:
			return count->visibleGames;
		case ES_SYSTEM_COUNT_TOTAL_GAMES:
			return count->totalGames;
		case ES_SYSTEM_COUNT_PLAY_COUNT:
			return count->playCount;
		case ES_SYSTEM_COUNT_FAVORITE_COUNT:
			return count->favoriteCount;
		case ES_SYSTEM_COUNT_HIDDEN_COUNT:
			return count->hiddenCount;
		case ES_SYSTEM_COUNT_GAMES_PLAYED:
			return count->gamesPlayed;
		default:
			return 0;
		}
	}

	int64_t hostCountInfoPlayTime(void*, void* info)
	{
		FakeCountInfo* count = static_cast<FakeCountInfo*>(info);
		return count != nullptr ? count->playTime : 0;
	}

	void hostCountInfoText(void*, void* info, uint8_t field, void* out, EsAppend append)
	{
		FakeCountInfo* count = static_cast<FakeCountInfo*>(info);
		if (count == nullptr)
			return;

		switch (field)
		{
		case ES_SYSTEM_COUNT_MOST_PLAYED:
			give(count->mostPlayed, out, append);
			break;
		case ES_SYSTEM_COUNT_LAST_PLAYED_DATE:
			give(count->lastPlayedDate, out, append);
			break;
		default:
			break;
		}
	}

	int64_t hostToTime(void* context, EsText value)
	{
		FakeModel* model = static_cast<FakeModel*>(context);
		return model != nullptr ? model->toTime(text(value)) : 0;
	}

	void hostFormatLocalDate(void* context, int64_t time, void* out, EsAppend append)
	{
		FakeModel* model = static_cast<FakeModel*>(context);
		if (model != nullptr)
			give(model->formatLocalDate(time), out, append);
	}

	void* hostSystemBindable(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		return data != nullptr ? static_cast<old_system_properties::Bindable*>(data) : nullptr;
	}

	void* hostRandomBindable(void*, void* system)
	{
		FakeSystem* data = asSystem(system);
		if (data == nullptr)
			return nullptr;
		if (data->mBindableRandom == nullptr)
			data->mBindableRandom = data->createRandom();
		return static_cast<old_system_properties::Bindable*>(data->mBindableRandom);
	}

	EsSystemPropertiesHost makeHost(FakeModel& model)
	{
		return {
			&model,
			hostName,
			hostFullName,
			hostManufacturer,
			hostThemeFolder,
			hostReleaseYear,
			hostHardwareType,
			hostLaunchCommand,
			hostGroup,
			hostFlag,
			hostBoolSetting,
			hostShowFlags,
			hostThemeLogo,
			hostFilterIndex,
			hostFilterFiltered,
			hostFilterLabel,
			hostIsCollectionsBundle,
			hostRootChildCount,
			hostGroupChildCount,
			hostGameCountInfo,
			hostCountInfoNumber,
			hostCountInfoPlayTime,
			hostCountInfoText,
			hostToTime,
			hostFormatLocalDate,
			hostSystemBindable,
			hostRandomBindable,
		};
	}

	std::string escape(const std::string& value)
	{
		std::string out;
		static const char hex[] = "0123456789ABCDEF";
		for (unsigned char byte : value)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				out += static_cast<char>(byte);
			else
			{
				out += "\\x";
				out += hex[byte >> 4];
				out += hex[byte & 15];
			}
		}
		return out;
	}

	std::vector<std::string> generateRandomNames()
	{
		std::vector<std::string> names;
		for (size_t i = 0; i < 2; i++)
			names.push_back(randomText(3));
		return names;
	}

	std::string join(const std::vector<std::string>& items)
	{
		std::string out;
		for (size_t i = 0; i < items.size(); i++)
		{
			if (i > 0)
				out += ", ";
			out += escape(items[i]);
		}
		return out;
	}

	// A bindable is a system or its lazy random, in the model that made it.
	long bindableKey(const FakeModel& model, const void* pointer)
	{
		if (pointer == nullptr)
			return -1;
		for (size_t i = 0; i < model.systems.size(); i++)
			if (pointer == static_cast<const void*>(static_cast<const old_system_properties::Bindable*>(&model.systems[i])))
				return static_cast<long>(i + 1);
		for (const auto& random : model.randoms)
			if (pointer == static_cast<const void*>(static_cast<const old_system_properties::Bindable*>(random.get())))
				return 1000 + static_cast<long>(random->place);
		return -2;
	}

	size_t failures = 0;
	size_t comparisons = 0;

	void fail(const char* what, size_t systemId, const std::string& property, const std::string& detail)
	{
		if (++failures <= 20)
			std::fprintf(stderr, "%s: system %zu property \"%s\": %s\n", what, systemId, escape(property).c_str(), detail.c_str());
	}

	bool sameProperty(const EsSystemProperty& rust, const std::string& rustText, const FakeModel& rustModel, const old_system_properties::BindableProperty& old, const FakeModel& oldModel, std::string& detail)
	{
		if (rust.kind != old.kind)
		{
			detail = "kind rust=" + std::to_string(rust.kind) + " old=" + std::to_string(old.kind);
			return false;
		}

		switch (rust.kind)
		{
		case Kind::String:
		case Kind::Path:
			if (rustText != old.text)
			{
				detail = "text rust=\"" + escape(rustText) + "\" old=\"" + escape(old.text) + "\"";
				return false;
			}
			return true;
		case Kind::Int:
			if (rust.integer != old.integer)
			{
				detail = "int rust=" + std::to_string(rust.integer) + " old=" + std::to_string(old.integer);
				return false;
			}
			return true;
		case Kind::Float:
			if (std::memcmp(&rust.number, &old.number, sizeof(double)) != 0)
			{
				detail = "float rust=" + std::to_string(rust.number) + " old=" + std::to_string(old.number);
				return false;
			}
			return true;
		case Kind::Bool:
			if (rust.boolean != old.boolean)
			{
				detail = std::string("bool rust=") + (rust.boolean ? "true" : "false") + " old=" + (old.boolean ? "true" : "false");
				return false;
			}
			return true;
		case Kind::BindableKind:
		{
			const long rustKey = bindableKey(rustModel, rust.bindable);
			const long oldKey = bindableKey(oldModel, old.bindable);
			if (rustKey != oldKey)
			{
				detail = "bindable rust=" + std::to_string(rustKey) + " old=" + std::to_string(oldKey);
				return false;
			}
			return true;
		}
		default:
			return true;
		}
	}

	void compareProperty(const FakeModel& model, size_t systemId, const std::string& property)
	{
		FakeModel oldModel(model);
		FakeModel rustModel(model);
		const EsSystemPropertiesHost host = makeHost(rustModel);

		std::string rustText;
		const EsSystemProperty rust = es_system_property(&host, &rustModel.systems[systemId], view(property), &rustText, Utils::RustText::append);
		const old_system_properties::BindableProperty old = old_system_properties::getProperty(&oldModel.systems[systemId], property);

		++comparisons;
		std::string detail;
		if (!sameProperty(rust, rustText, rustModel, old, oldModel, detail))
			fail("property", systemId, property, detail);

		if (rustModel.log != oldModel.log)
			fail("calls", systemId, property, "rust=\"" + join(rustModel.log) + "\" old=\"" + join(oldModel.log) + "\"");

		const size_t rustRandoms = rustModel.randoms.size();
		const size_t oldRandoms = oldModel.randoms.size();
		if (rustRandoms != oldRandoms)
			fail("random creations", systemId, property, "rust=" + std::to_string(rustRandoms) + " old=" + std::to_string(oldRandoms));
	}

	const char* kindName(uint8_t kind)
	{
		switch (kind)
		{
		case ES_SYSTEM_PROPERTY_STRING:
			return "string";
		case ES_SYSTEM_PROPERTY_PATH:
			return "path";
		case ES_SYSTEM_PROPERTY_INT:
			return "int";
		case ES_SYSTEM_PROPERTY_FLOAT:
			return "float";
		case ES_SYSTEM_PROPERTY_BOOL:
			return "bool";
		case ES_SYSTEM_PROPERTY_BINDABLE:
			return "bindable";
		default:
			return "null";
		}
	}

	void expectProperty(const EsSystemPropertiesHost& host, FakeModel& model, const std::string& property, uint8_t kind, const std::string& textValue, int32_t integerValue, bool booleanValue, const char* detailName = "explicit")
	{
		++comparisons;
		std::string out;
		const EsSystemProperty value = es_system_property(&host, &model.systems[0], view(property), &out, Utils::RustText::append);
		if (value.kind != kind)
		{
			fail(detailName, 0, property, "kind " + std::string(kindName(value.kind)) + " expected " + kindName(kind));
			return;
		}
		if (value.kind == ES_SYSTEM_PROPERTY_STRING || value.kind == ES_SYSTEM_PROPERTY_PATH)
		{
			if (out != textValue)
				fail(detailName, 0, property, "text \"" + escape(out) + "\" expected \"" + escape(textValue) + "\"");
		}
		else if (value.kind == ES_SYSTEM_PROPERTY_INT)
		{
			if (value.integer != integerValue)
				fail(detailName, 0, property, "int " + std::to_string(value.integer));
		}
		else if (value.kind == ES_SYSTEM_PROPERTY_BOOL)
		{
			if (value.boolean != booleanValue)
				fail(detailName, 0, property, std::string("bool ") + (value.boolean ? "true" : "false"));
		}
	}

	void explicitLazyChecks()
	{
		FakeModel model;
		model.systems.resize(2);
		model.wire();
		FakeSystem& system = model.systems[0];
		system.metadata.name = "snes";
		system.metadata.fullName = "Super Nintendo";
		system.showCheevosIcon = false;
		system.settings["ShowCheevosIcon"] = true;
		system.hasTheme = false;
		system.hasCountInfo = true;
		system.countInfo.totalGames = 10;
		system.countInfo.visibleGames = 10;
		system.countInfo.playTime = 0;
		system.countInfo.lastPlayedDate = "20240102T030405";
		system.settings["ShowManualIcon"] = true;
		system.hasFilterIndex = true;
		system.filterIndex.filtered = true;
		system.filterIndex.label = "genre:Action";
		system.env.mGroup = "snes";

		auto run = [&](const std::string& property, const std::vector<std::string>& expectedLog)
		{
			FakeModel rustModel(model);
			const EsSystemPropertiesHost host = makeHost(rustModel);
			std::string out;
			es_system_property(&host, &rustModel.systems[0], view(property), &out, Utils::RustText::append);
			++comparisons;
			if (rustModel.log != expectedLog)
				fail("lazy", 0, property, "calls \"" + join(rustModel.log) + "\" expected \"" + join(expectedLog) + "\"");
		};

		run("name", {});
		run("collection", { "isCollection" });
		run("showCheevos", { "getShowCheevosIcon" });
		run("showManual", { "getBoolSetting:ShowManualIcon" });
		run("showFlags", { "getShowFlags" });
		run("hasfilter", { "getIndex:0", "isFiltered" });
		run("filter", { "getIndex:0", "isFiltered", "getDisplayLabel:1" });
		run("image", { "getTheme", "getGameCountInfo" });
		run("asset", { "getGameCountInfo" });
		run("ascollection", { "isCollection" });
		run("random", { "createRandom" });
		run("played", { "getGameCountInfo" });
		run("unknown", { "getGameCountInfo" });
		const std::string formattedDate = "formatLocalDate:" + std::to_string(fakeToTime("20240102T030405"));
		run("lastPlayedDate", { "getGameCountInfo", "toTime:20240102T030405", formattedDate });
		run("lastPlayedDateTime", { "getGameCountInfo", "toTime:20240102T030405" });

		system.theme.logoElement.hasPath = false;
		system.hasTheme = true;
		system.theme.hasLogoElement = true;
		run("logo", { "getTheme", "getElement:system:logo:image", "has:path" });

		system.hasFilterIndex = false;
		run("filter", { "getIndex:0" });

		system.hasCountInfo = false;
		run("lastPlayedDate", { "getGameCountInfo" });

		FakeModel bundleModel;
		bundleModel.systems.resize(1);
		bundleModel.wire();
		bundleModel.systems[0].rootFolder.childCount = 3;
		bundleModel.bundlePlace = 0;
		FakeModel rustBundle(bundleModel);
		const EsSystemPropertiesHost bundleHost = makeHost(rustBundle);
		std::string out;
		es_system_property(&bundleHost, &rustBundle.systems[0], view("subSystems"), &out, Utils::RustText::append);
		++comparisons;
		if (rustBundle.log != std::vector<std::string>{ "isCustomCollectionsBundle", "getRootFolder", "getChildCount" })
			fail("lazy", 0, "subSystems", "calls \"" + join(rustBundle.log) + "\"");

		FakeModel groupModel;
		groupModel.systems.resize(2);
		groupModel.wire();
		groupModel.systems[0].metadata.name = "g";
		groupModel.systems[0].env.mGroup = "g";
		groupModel.systems[1].metadata.name = "child";
		groupModel.systems[1].env.mGroup = "g";
		FakeModel rustGroup(groupModel);
		const EsSystemPropertiesHost groupHost = makeHost(rustGroup);
		out.clear();
		const EsSystemProperty subsystems = es_system_property(&groupHost, &rustGroup.systems[0], view("subSystems"), &out, Utils::RustText::append);
		++comparisons;
		if (subsystems.kind != ES_SYSTEM_PROPERTY_INT || subsystems.integer != 2)
			fail("lazy", 0, "subSystems", "int " + std::to_string(subsystems.integer));
		if (rustGroup.log != std::vector<std::string>{ "isCustomCollectionsBundle", "getGroupChildSystemNames:g" })
			fail("lazy", 0, "subSystems", "calls \"" + join(rustGroup.log) + "\"");
	}

	void explicitEdgeCases()
	{
		FakeModel model;
		model.systems.resize(1);
		model.wire();
		FakeSystem& system = model.systems[0];
		system.metadata.name = std::string("a\0b\xFF", 4);
		system.metadata.fullName = std::string("Full\0Name\xFF", 10);
		system.metadata.manufacturer = std::string("\xFF\0", 2);
		system.metadata.themeFolder = "theme";
		system.metadata.releaseYear = 2147483647;
		system.metadata.hardwareType = std::string("hard\0ware", 9);
		system.env.mLaunchCommand = std::string("cmd\0\xFF", 5);
		system.env.mGroup = "group";
		system.collection = true;
		system.showCheevosIcon = true;
		system.showFavoritesIcon = true;
		system.showParentFolder = true;
		system.keyboardMapping = true;
		system.cheevosSupported = true;
		system.netplaySupported = true;
		system.showFlags = -7;
		for (const char* setting : { "ShowManualIcon", "ShowSaveStates", "ShowCheevosIcon", "ShowGunIconOnGames", "ShowWheelIconOnGames", "ShowTrackballIconOnGames", "ShowSpinnerIconOnGames" })
			system.settings[setting] = true;
		system.hasTheme = true;
		system.theme.hasLogoElement = true;
		system.theme.logoElement.hasPath = true;
		system.theme.logoElement.path = std::string("logo\0\xFF.png", 11);
		system.hasFilterIndex = true;
		system.filterIndex.filtered = true;
		system.filterIndex.label = std::string("filter\0\xFF", 8);
		system.rootFolder.childCount = 2147483650ull;   // (int) truncates it in C++
		system.hasCountInfo = true;
		system.countInfo.visibleGames = -3;
		system.countInfo.totalGames = 5;
		system.countInfo.playCount = -1;
		system.countInfo.favoriteCount = 0;
		system.countInfo.hiddenCount = 2147483647;
		system.countInfo.gamesPlayed = -2147483648;
		system.countInfo.playTime = 90061;
		system.countInfo.mostPlayed = std::string("best\0\xFF", 6);
		system.countInfo.lastPlayedDate = "20240102T030405";

		for (const std::string& property : propertyNames())
			compareProperty(model, 0, property);

		const std::vector<std::string> extraNames = { "ascollection\0x", std::string("\xFF\xFE", 2), "random " };
		for (const std::string& property : extraNames)
			compareProperty(model, 0, property);

		FakeModel rustNull(model);
		const EsSystemPropertiesHost host = makeHost(rustNull);
		for (const std::string& property : propertyNames())
		{
			++comparisons;
			std::string out;
			const EsSystemProperty value = es_system_property(&host, nullptr, view(property), &out, Utils::RustText::append);
			const bool isHardwareType = property == "hardwareType";
			bool ok = true;
			if (property == "name" || property == "fullName" || property == "manufacturer" || property == "theme" || property == "releaseYear" || property == "command" || property == "group" || property == "filter")
				ok = value.kind == ES_SYSTEM_PROPERTY_STRING && out.empty();
			else if (isHardwareType)
				ok = value.kind == ES_SYSTEM_PROPERTY_STRING && out == "system";
			else if (property == "collection" || property == "showManual" || property == "showSaveStates" || property == "showCheevos" || property == "showFavorites" || property == "showGun" || property == "showWheel" || property == "showTrackball" || property == "showSpinner" || property == "showParentFolder" || property == "hasKeyboardMapping" || property == "isCheevosSupported" || property == "isNetplaySupported" || property == "hasfilter")
				ok = value.kind == ES_SYSTEM_PROPERTY_BOOL && !value.boolean;
			else if (property == "showFlags")
				ok = value.kind == ES_SYSTEM_PROPERTY_INT && value.integer == 0;
			else if (property == "ascollection" || property == "asCollection")
				ok = value.kind == ES_SYSTEM_PROPERTY_NULL;
			else if (property == "random")
				ok = value.kind == ES_SYSTEM_PROPERTY_BINDABLE && value.bindable == nullptr;
			else if (property == "image" || property == "logo")
				ok = value.kind == ES_SYSTEM_PROPERTY_NULL;
			else if (property == "subSystems")
				ok = value.kind == ES_SYSTEM_PROPERTY_INT && value.integer == 1;
			else if (property == "total" || property == "played" || property == "favorites" || property == "hidden" || property == "gamesPlayed" || property == "mostPlayed" || property == "gameTime" || property == "lastPlayedDate" || property == "lastPlayedDateTime")
				ok = value.kind == ES_SYSTEM_PROPERTY_NULL;
			else
				ok = value.kind == ES_SYSTEM_PROPERTY_NULL;
			if (!ok)
				fail("null system", 0, property, "kind " + std::string(kindName(value.kind)));
		}
		++comparisons;
		if (!rustNull.log.empty())
			fail("null system", 0, "", "calls \"" + join(rustNull.log) + "\"");
	}

	void compareAllNames()
	{
		for (size_t round = 0; round < 250; round++)
		{
			FakeModel model;
			generateModel(model);
			std::vector<std::string> names = propertyNames();
			const std::vector<std::string> extra = generateRandomNames();
			names.insert(names.end(), extra.cbegin(), extra.cend());
			for (size_t systemId = 0; systemId < model.systems.size(); systemId++)
				for (const std::string& property : names)
					compareProperty(model, systemId, property);
		}
	}
}   // namespace

int main()
{
	explicitLazyChecks();
	explicitEdgeCases();
	compareAllNames();

	std::printf("%zu comparisons, %zu different\n", comparisons, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
