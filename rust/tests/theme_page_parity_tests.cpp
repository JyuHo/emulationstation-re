// Compares the page of a theme and of the list of a system in Rust with the C++ code it replaced:
// GuiMenuTheme.cpp, GuiMenuUI.cpp, GuiMenuThemeGamelist.cpp, GuiMenuThemeApply.cpp,
// GuiMenuThemeSubsets.cpp, GuiGamelistOptionsView.cpp and GuiGamelistOptions.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_theme_page.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261231);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			std::printf("FAILED %s\n", what.c_str());
	}

	EsText asText(const std::string& value)
	{
		return { reinterpret_cast<const uint8_t*>(value.data()), value.size() };
	}

	std::string text(EsText value)
	{
		if (value.length == 0)
			return "";
		return std::string(reinterpret_cast<const char*>(value.data), value.length);
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	struct Label
	{
		std::string text;
		bool translated = false;
	};

	Label source(const char* text, bool translated = true)
	{
		return { text, translated };
	}

	bool sameLabel(const Label& a, const Label& b)
	{
		return a.text == b.text && a.translated == b.translated;
	}

	Label copyLabel(const EsRowLabel& label)
	{
		return { text(label.text), label.isTranslated };
	}

	std::string translate(const std::string& value)
	{
		static const std::map<std::string, std::string> words = {
			{ "AUTO", "AUTO_FR" },
			{ "YES", "OUI" },
			{ "NO", "NON" },
			{ "UNLIMITED", "ILLIMITE" },
			{ "BEFORE NAME", "AVANT NOM" },
			{ "AFTER NAME", "APRES NOM" },
			{ "always", "toujours" },
			{ "never", "jamais" },
			{ "having multiple games", "plusieurs jeux" },
			{ "automatic", "automatique" },
			{ "basic", "base" },
			{ "detailed", "detail" },
			{ "video", "video_fr" },
			{ "grid", "grille" },
		};
		const auto found = words.find(value);
		return found == words.cend() ? value : found->second;
	}

	std::string upper(std::string value)
	{
		for (char& letter : value)
			if (letter >= 'a' && letter <= 'z')
				letter = static_cast<char>(letter - 'a' + 'A');
		return value;
	}

	std::string shown(const Label& label)
	{
		return label.translated ? translate(label.text) : label.text;
	}

	// The options that GuiMenuThemeGamelist.cpp added, in their order.
	struct OldOption
	{
		const char* group;
		const char* label;
		const char* key;
		EsCommonValue common;
		bool reloadsGames;
		bool resetsNames;
	};

	const OldOption OLD_OPTIONS[] = {
		{ "GAMELIST OPTIONS", "SHOW FAVORITES ON TOP", "FavoritesFirst", EsCommonValue::Switch, false, false },
		{ "", "SHOW HIDDEN FILES", "ShowHiddenFiles", EsCommonValue::Switch, false, false },
		{ "", "DIRECTORY DEPTH TO INDEX", "IndexDirectoryDepth", EsCommonValue::Number, true, false },
		{ "", "SHOW FOLDERS", "FolderViewMode", EsCommonValue::Text, false, false },
		{ "", "SHOW '..' PARENT FOLDER", "ShowParentFolder", EsCommonValue::Switch, false, false },
		{ "ICONS", "SHOW TAGS ICONS", "ShowTags", EsCommonValue::Choice, false, false },
		{ "", "SHOW REGION FLAG", "ShowFlags", EsCommonValue::Choice, false, false },
		{ "", "SHOW SAVESTATE ICON", "ShowSaveStates", EsCommonValue::Switch, false, false },
		{ "", "SHOW MANUAL ICON", "ShowManualIcon", EsCommonValue::Switch, false, false },
		{ "", "SHOW RETROACHIEVEMENTS ICON", "ShowCheevosIcon", EsCommonValue::Switch, false, false },
		{ "", "SHOW GUN ICON", "ShowGunIconOnGames", EsCommonValue::Switch, false, false },
		{ "", "SHOW WHEEL ICON", "ShowWheelIconOnGames", EsCommonValue::Switch, false, false },
		{ "", "SHOW TRACKBALL ICON", "ShowTrackballIconOnGames", EsCommonValue::Switch, false, false },
		{ "", "SHOW SPINNER ICON", "ShowSpinnerIconOnGames", EsCommonValue::Switch, false, false },
		{ "", "SHOW FILENAMES INSTEAD", "ShowFilenames", EsCommonValue::Switch, false, true },
	};

	struct GotOption
	{
		Label group;
		Label label;
		std::string key;
		EsCommonValue common;
		bool reloadsGames;
		bool resetsNames;
	};

	void addOption(void* out, size_t at, const EsListOption* option)
	{
		auto* options = static_cast<std::vector<GotOption>*>(out);
		options->push_back({ copyLabel(option->group), copyLabel(option->label), text(option->key), option->common, option->reloadsGames, option->resetsNames });
		check(at + 1 == options->size(), "the place of an option");
	}

	void testListOptions()
	{
		std::vector<GotOption> got;
		es_list_options(&got, addOption);
		check(got.size() == std::size(OLD_OPTIONS), "the number of options of a system");
		for (size_t i = 0; i < std::min(got.size(), std::size(OLD_OPTIONS)); ++i)
		{
			const OldOption& old = OLD_OPTIONS[i];
			const std::string name = old.key;
			check(got[i].key == old.key, name + ": the setting");
			check(got[i].common == old.common, name + ": the kind of value");
			check(got[i].reloadsGames == old.reloadsGames, name + ": reloads the games");
			check(got[i].resetsNames == old.resetsNames, name + ": resets the names");
			check(sameLabel(got[i].label, source(old.label)), name + ": the label");
			check(sameLabel(got[i].group, old.group[0] == '\0' ? Label{} : source(old.group)), name + ": the group");
		}
	}

	struct OldChoice
	{
		Label label;
		std::string value;
		bool chosen = false;
	};

	std::vector<OldChoice> oldChoices(const OldOption& option, const std::string& current)
	{
		std::vector<OldChoice> choices;
		const auto add = [&](const char* label, const char* value, bool chosen)
		{ choices.push_back({ source(label), value, chosen }); };
		const auto addRaw = [&](const std::string& label, const std::string& value, bool chosen)
		{ choices.push_back({ { label, false }, value, chosen }); };

		if (option.common == EsCommonValue::Switch)
		{
			add("AUTO", "", current.empty() || current == "auto");
			add("YES", "1", current == "1");
			add("NO", "0", current == "0");
			return choices;
		}

		if (option.common == EsCommonValue::Choice)
		{
			// addRange selected the first choice when none was selected; the value of AUTO was "auto".
			add("AUTO", "auto", current == "auto");
			if (std::strcmp(option.key, "ShowTags") == 0)
			{
				add("BEFORE NAME", "0", current == "0");
				add("AFTER NAME", "1", current == "1");
				add("NO", "2", current == "2");
			}
			else
			{
				add("NO", "0", current == "0");
				add("BEFORE NAME", "1", current == "1");
				add("AFTER NAME", "2", current == "2");
			}
			if (std::none_of(choices.cbegin(), choices.cend(), [](const OldChoice& choice)
			        { return choice.chosen; }))
				choices[0].chosen = true;
			return choices;
		}

		if (option.common == EsCommonValue::Number)
		{
			add("AUTO", "", current.empty() || current == "auto");
			add("UNLIMITED", "0", current == "0");
			for (int i = 1; i <= 10; ++i)
			{
				const std::string number = std::to_string(i);
				addRaw(number, number, current == number);
			}
			if (std::none_of(choices.cbegin(), choices.cend(), [](const OldChoice& choice)
			        { return choice.chosen; }))
				addRaw(current, current, true);
			return choices;
		}

		add("AUTO", "", current.empty() || current == "auto");
		add("always", "always", current == "always");
		add("never", "never", current == "never");
		add("having multiple games", "having multiple games", current == "having multiple games");
		return choices;
	}

	struct GotChoices
	{
		std::vector<OldChoice> choices;
	};

	void addChoice(void* out, const EsRowLabel* label, EsText value, bool chosen)
	{
		static_cast<GotChoices*>(out)->choices.push_back({ copyLabel(*label), text(value), chosen });
	}

	void testChoices()
	{
		static const char* switchValues[] = { "", "auto", "1", "0" };
		static const char* choiceValues[] = { "", "auto", "0", "1", "2", "9", "BEFORE NAME" };
		static const char* numberValues[] = { "", "auto", "0", "1", "5", "10", "11", "15", "-1", "abc" };
		static const char* textValues[] = { "", "auto", "always", "never", "having multiple games" };

		for (size_t i = 0; i < std::size(OLD_OPTIONS); ++i)
		{
			const OldOption& option = OLD_OPTIONS[i];
			const char* const* values = nullptr;
			size_t count = 0;
			if (option.common == EsCommonValue::Switch)
			{
				values = switchValues;
				count = std::size(switchValues);
			}
			else if (option.common == EsCommonValue::Choice)
			{
				values = choiceValues;
				count = std::size(choiceValues);
			}
			else if (option.common == EsCommonValue::Number)
			{
				values = numberValues;
				count = std::size(numberValues);
			}
			else
			{
				values = textValues;
				count = std::size(textValues);
			}
			for (size_t v = 0; v < count; ++v)
			{
				const std::string current = values[v];
				GotChoices got;
				es_list_option_choices(i, asText(current), &got, addChoice);
				const std::vector<OldChoice> expected = oldChoices(option, current);
				check(got.choices.size() == expected.size(), std::string(option.key) + ": number of choices for \"" + current + "\"");
				for (size_t j = 0; j < std::min(got.choices.size(), expected.size()); ++j)
				{
					const std::string where = std::string(option.key) + " [" + current + "] choice " + std::to_string(j);
					check(got.choices[j].value == expected[j].value, where + ": value");
					check(got.choices[j].chosen == expected[j].chosen, where + ": chosen");
					check(sameLabel(got.choices[j].label, expected[j].label), where + ": label");
				}
			}
		}
	}

	std::string intOf(const char* value)
	{
		// Settings::IndexDirectoryDepth() parsed the value of the settings as an int.
		return std::to_string(std::atoi(value));
	}

	OldChoice oldDefault(const OldOption& option, const std::string& common)
	{
		if (option.common == EsCommonValue::Switch)
			return { source(common == "1" ? "YES" : "NO"), "", false };

		if (option.common == EsCommonValue::Choice)
		{
			if (std::strcmp(option.key, "ShowTags") == 0)
			{
				if (common == "1")
					return { source("AFTER NAME"), "", false };
				if (common == "2")
					return { source("NO"), "", false };
				return { source("BEFORE NAME"), "", false };
			}
			if (common == "1")
				return { source("BEFORE NAME"), "", false };
			if (common == "2")
				return { source("AFTER NAME"), "", false };
			return { source("NO"), "", false };
		}

		if (option.common == EsCommonValue::Number)
		{
			const int depth = std::atoi(common.c_str());
			if (depth <= 0)
				return { source("UNLIMITED"), "", false };
			return { { std::to_string(depth), false }, "", false };
		}

		if (common.empty())
			return { { "", false }, "", false };
		return { { common, true }, "", false };
	}

	std::string oldDefaultText(const OldOption& option, const std::string& common)
	{
		const OldChoice choice = oldDefault(option, common);
		std::string value = shown(choice.label);
		if (option.common == EsCommonValue::Text)
			value = upper(value);
		return value;
	}

	void testDefaults()
	{
		static const char* switchValues[] = { "1", "0" };
		static const char* choiceValues[] = { "", "auto", "0", "1", "2", "9" };
		static const char* numberValues[] = { "-5", "-1", "0", "1", "4", "10", "15" };
		static const char* textValues[] = { "", "always", "never", "having multiple games", "something" };

		for (size_t i = 0; i < std::size(OLD_OPTIONS); ++i)
		{
			const OldOption& option = OLD_OPTIONS[i];
			const char* const* values = nullptr;
			size_t count = 0;
			if (option.common == EsCommonValue::Switch)
			{
				values = switchValues;
				count = std::size(switchValues);
			}
			else if (option.common == EsCommonValue::Choice)
			{
				values = choiceValues;
				count = std::size(choiceValues);
			}
			else if (option.common == EsCommonValue::Number)
			{
				values = numberValues;
				count = std::size(numberValues);
			}
			else
			{
				values = textValues;
				count = std::size(textValues);
			}

			for (size_t v = 0; v < count; ++v)
			{
				std::string common = values[v];
				if (option.common == EsCommonValue::Number)
					common = intOf(values[v]);
				const Label got = copyLabel(es_list_option_default(i, asText(common)));
				const OldChoice expected = oldDefault(option, common);
				const std::string where = std::string(option.key) + " default [" + common + "]";
				check(got.translated == expected.label.translated, where + ": translated");
				check(got.text == expected.label.text, where + ": source text");
				std::string gotText = shown(got);
				if (option.common == EsCommonValue::Text)
					gotText = upper(gotText);
				check(gotText == oldDefaultText(option, common), where + ": shown text");
			}
		}
	}

	void testKeptChoice()
	{
		static const char* values[] = { "", "0", "dark", "light", "theme", "a b" };
		for (const char* chosenValue : values)
			for (const char* commonValue : values)
				for (const char* themeValue : values)
					for (int isSystem = 0; isSystem < 2; ++isSystem)
					{
						const std::string chosen = chosenValue;
						const std::string common = commonValue;
						const std::string theme = themeValue;
						std::string expected = chosen;
						if (isSystem)
						{
							if (!chosen.empty())
							{
								const std::string usual = common.empty() ? theme : common;
								if (chosen == usual)
									expected.clear();
							}
						}
						else if (chosen == theme)
							expected.clear();

						const std::string got = text(es_theme_kept_choice(asText(chosen), isSystem != 0, asText(common), asText(theme)));
						check(got == expected, "kept choice for \"" + chosen + "\", system " + std::to_string(isSystem) + ", common \"" + common + "\", theme \"" + theme + "\"");
					}
	}

	const char* const GRID_SIZES[] = { "automatic", "1x1", "1x2", "1x3", "1x4", "1x5", "1x6", "1x7", "2x1", "2x2", "2x3", "2x4", "2x5", "2x6", "2x7",
		"3x1", "3x2", "3x3", "3x4", "3x5", "3x6", "3x7", "4x1", "4x2", "4x3", "4x4", "4x5", "4x6", "4x7", "5x1", "5x2", "5x3", "5x4", "5x5", "5x6", "5x7",
		"6x1", "6x2", "6x3", "6x4", "6x5", "6x6", "6x7", "7x1", "7x2", "7x3", "7x4", "7x5", "7x6", "7x7" };

	void testGridSetting()
	{
		for (const char* value : GRID_SIZES)
		{
			const std::string size = value;
			std::string got;
			es_theme_grid_setting(asText(size), &got, append);

			std::string expected;
			const size_t divider = size.find('x');
			if (divider != std::string::npos)
			{
				const std::string first = size.substr(0, divider);
				const std::string second = size.substr(divider + 1);
				const float x = static_cast<float>(std::strtod(first.c_str(), nullptr));
				const float y = static_cast<float>(std::strtod(second.c_str(), nullptr));
				expected = std::to_string(x) + " " + std::to_string(y);
				auto replaceAll = [](std::string value, const std::string& what, const std::string& with)
				{
					for (size_t at = value.find(what); at != std::string::npos; at = value.find(what, at + with.size()))
						value.replace(at, what.size(), with);
					return value;
				};
				expected = replaceAll(expected, ".000000", "");
				expected = replaceAll(expected, "0 0", "");
			}
			check(got == expected, "grid setting for \"" + size + "\"");
		}
	}

	struct ResetCollector
	{
		std::map<std::string, int> calls;
	};
	ResetCollector* resetCollector = nullptr;

	void collectReset(EsText name)
	{
		(*resetCollector).calls[text(name)]++;
	}

	void testReset()
	{
		static const char* settingNames[] = { "GamelistViewStyle", "DefaultGridSize", "ThemeRegionName", "Volume", "subset.a", "subset.", "subsetting.x", "snes.ShowFilenames" };
		static const char* systemNames[] = { "snes", "megadrive", "", "nes" };
		for (int round = 0; round < 200; ++round)
		{
			std::vector<std::string> settings;
			const int settingCount = below(10);
			for (int i = 0; i < settingCount; ++i)
				settings.push_back(settingNames[below(std::size(settingNames))]);

			std::vector<std::string> systems;
			const int systemCount = below(5);
			for (int i = 0; i < systemCount; ++i)
				systems.push_back(systemNames[below(std::size(systemNames))]);

			std::vector<EsText> settingViews;
			settingViews.reserve(settings.size());
			for (const std::string& name : settings)
				settingViews.push_back(asText(name));
			std::vector<EsText> systemViews;
			systemViews.reserve(systems.size());
			for (const std::string& name : systems)
				systemViews.push_back(asText(name));

			ResetCollector got;
			resetCollector = &got;
			es_theme_reset({ settingViews.data(), settingViews.size() }, { systemViews.data(), systemViews.size() }, collectReset);

			std::map<std::string, int> expected;
			static const char* themeSettings[] = { "GamelistViewStyle", "DefaultGridSize", "ThemeRegionName", "ThemeColorSet", "ThemeIconSet", "ThemeMenu", "ThemeSystemView", "ThemeGamelistView" };
			for (const char* name : themeSettings)
				expected[name]++;
			for (const std::string& name : settings)
				if (name.rfind("subset.", 0) == 0)
					expected[name]++;
			// Every per-system option of the view customization, and the file extensions that it hides.
			static const char* perSystem[] = { "FavoritesFirst", "ShowHiddenFiles", "IndexDirectoryDepth", "FolderViewMode", "ShowParentFolder", "ShowTags", "ShowFlags",
				"ShowSaveStates", "ShowManualIcon", "ShowCheevosIcon", "ShowGunIconOnGames", "ShowWheelIconOnGames", "ShowTrackballIconOnGames", "ShowSpinnerIconOnGames",
				"ShowFilenames", "HiddenExt" };
			for (const std::string& system : systems)
				for (const char* name : perSystem)
					expected[system + "." + name]++;

			const std::map<std::string, int> gotOnce = [&]()
			{
				// The old code emptied each name once (it set two of them twice, without effect).
				std::map<std::string, int> once;
				for (const auto& [name, count] : got.calls)
					once[name] = 1;
				return once;
			}();
			std::map<std::string, int> expectedOnce;
			for (const auto& [name, count] : expected)
				expectedOnce[name] = 1;
			check(gotOnce == expectedOnce, "the settings emptied by a reset");
		}
		resetCollector = nullptr;
	}

	void testOwnViewAndConfiguration()
	{
		static const char* ownViews[] = { "basic", "detailed", "grid", "video", "gamecarousel" };
		for (const char* view : ownViews)
			check(es_theme_is_own_view(asText(view)), std::string("own view ") + view);
		static const char* otherViews[] = { "", "automatic", "menu", "system", "screen", "splash", "Basic", "my view" };
		for (const char* view : otherViews)
			check(!es_theme_is_own_view(EsText{ reinterpret_cast<const uint8_t*>(view), std::strlen(view) }), std::string("not own view ") + view);

		for (int hasSubsets = 0; hasSubsets < 2; ++hasSubsets)
			for (int hasGrid = 0; hasGrid < 2; ++hasGrid)
				check(es_theme_shows_configuration(hasSubsets != 0, hasGrid != 0) == (hasSubsets != 0 || hasGrid != 0), "configuration shown");
	}

	struct OldView
	{
		std::string name;
		std::string displayName;
	};

	struct Style
	{
		Label label;
		std::string value;
		bool chosen = false;
	};

	std::vector<Style> oldConfigStyles(const std::vector<OldView>& views, bool hasSystem, const std::string& preference, bool preferenceExists)
	{
		std::vector<Style> styles;
		styles.push_back({ source("automatic"), "automatic", false });
		if (hasSystem)
		{
			for (const OldView& view : views)
			{
				const bool own = view.name == "basic" || view.name == "detailed" || view.name == "grid" || view.name == "video" || view.name == "gamecarousel";
				styles.push_back({ own ? source(view.name.c_str()) : Label{ view.displayName, false }, view.name, false });
			}
		}
		else
		{
			styles.push_back({ source("basic"), "basic", false });
			styles.push_back({ source("detailed"), "detailed", false });
		}
		std::string wanted = preferenceExists ? preference : "automatic";
		if (std::none_of(styles.cbegin(), styles.cend(), [&](const Style& style)
		        { return style.value == wanted; }))
			wanted = "automatic";
		for (Style& style : styles)
			style.chosen = style.value == wanted;
		return styles;
	}

	std::vector<Style> oldSimpleStyles(const std::vector<OldView>& views, bool hasSystem, const std::string& preference, bool preferenceExists)
	{
		std::vector<Style> styles;
		styles.push_back({ source("automatic"), "automatic", false });
		if (hasSystem)
			for (const OldView& view : views)
				styles.push_back({ { view.displayName, false }, view.name, false });
		else
		{
			styles.push_back({ source("basic"), "basic", false });
			styles.push_back({ source("detailed"), "detailed", false });
			styles.push_back({ source("video"), "video", false });
			styles.push_back({ source("grid"), "grid", false });
		}
		std::string wanted = preferenceExists ? preference : "automatic";
		for (Style& style : styles)
			style.chosen = style.value == wanted;
		return styles;
	}

	struct GotStyles
	{
		std::vector<Style> styles;
	};

	void addStyle(void* out, const EsRowLabel* label, EsText value, bool chosen)
	{
		static_cast<GotStyles*>(out)->styles.push_back({ copyLabel(*label), text(value), chosen });
	}

	void checkStyles(const GotStyles& got, const std::string& where, const std::vector<Style>& expected)
	{
		const std::vector<Style>& found = got.styles;
		check(found.size() == expected.size(), where + ": count");
		for (size_t i = 0; i < std::min(found.size(), expected.size()); ++i)
		{
			check(found[i].label.text == expected[i].label.text && found[i].label.translated == expected[i].label.translated, where + ": label " + std::to_string(i));
			check(found[i].value == expected[i].value, where + ": value " + std::to_string(i));
			check(found[i].chosen == expected[i].chosen, where + ": chosen " + std::to_string(i));
		}
	}

	OldView randomView()
	{
		static const char* names[] = { "basic", "detailed", "grid", "video", "gamecarousel", "Cinema", "My View", "", "menu" };
		static const char* displays[] = { "", "Cinema", "Mon Affichage", "Basic" };
		return { names[below(std::size(names))], displays[below(std::size(displays))] };
	}

	void testStyles()
	{
		for (int round = 0; round < 300; ++round)
		{
			std::vector<OldView> views;
			const int count = below(5);
			for (int i = 0; i < count; ++i)
				views.push_back(randomView());

			std::vector<EsThemeStyleView> nativeViews;
			nativeViews.reserve(views.size());
			for (const OldView& view : views)
				nativeViews.push_back({ asText(view.name), asText(view.displayName) });

			const bool hasSystem = below(2) == 0;
			static const char* preferences[] = { "", "automatic", "basic", "detailed", "grid", "video", "gamecarousel", "Cinema", "missing" };
			const std::string preference = preferences[below(std::size(preferences))];
			const bool preferenceExists = below(2) == 0;

			GotStyles simple;
			es_theme_simple_styles({ nativeViews.data(), nativeViews.size() }, hasSystem, asText(preference), preferenceExists, &simple, addStyle);
			const std::vector<Style> expectedSimple = oldSimpleStyles(views, hasSystem, preference, preferenceExists);
			checkStyles(simple, "simple styles", expectedSimple);

			GotStyles config;
			const bool show = es_theme_config_styles({ nativeViews.data(), nativeViews.size() }, hasSystem, asText(preference), preferenceExists, &config, addStyle);
			const std::vector<Style> expectedConfig = oldConfigStyles(views, hasSystem, preference, preferenceExists);
			check(show == (!hasSystem || views.size() > 1), "config styles shown");
			checkStyles(config, "config styles", expectedConfig);
		}
	}

	void testGridSizeChoices()
	{
		const std::pair<float, float> overrides[] = { { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 5.0f, 3.0f }, { 7.0f, 7.0f }, { 8.0f, 8.0f }, { 0.5f, 0.5f }, { -1.0f, -1.0f }, { 5.9f, 3.2f } };
		for (const auto& [overrideX, overrideY] : overrides)
		{
			GotStyles got;
			es_theme_grid_size_choices(overrideX, overrideY, &got, addStyle);

			std::vector<Style> expected;
			const std::string wanted = std::to_string(static_cast<int>(overrideX)) + "x" + std::to_string(static_cast<int>(overrideY));
			bool found = false;
			for (const char* size : GRID_SIZES)
			{
				const bool chosen = (overrideX == 0.0f && overrideY == 0.0f && std::strcmp(size, "automatic") == 0) || wanted == size;
				found = found || chosen;
				expected.push_back({ source(size), size, chosen });
			}
			if (!found)
			{
				for (Style& style : expected)
					style.chosen = false;
				expected[0].chosen = true;
			}
			checkStyles(got, "grid sizes for " + std::to_string(overrideX) + "x" + std::to_string(overrideY), expected);
		}
	}

	void testSubsetOrder()
	{
		for (int round = 0; round < 500; ++round)
		{
			const size_t count = static_cast<size_t>(below(20));
			std::vector<uint8_t> applies(count);
			for (uint8_t& value : applies)
				value = below(2) == 0 ? 0 : 1;

			std::vector<size_t> got;
			es_theme_subset_order(applies.data(), applies.size(), &got, [](void* out, size_t place)
			    { static_cast<std::vector<size_t>*>(out)->push_back(place); });

			std::vector<size_t> expected;
			for (size_t i = 0; i < count; ++i)
				if (applies[i] == 0)
					expected.push_back(i);
			for (size_t i = 0; i < count; ++i)
				if (applies[i] != 0)
					expected.push_back(i);
			check(got == expected, "the order of the subsets");
		}

		std::vector<size_t> empty;
		es_theme_subset_order(nullptr, 0, &empty, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		check(empty.empty(), "no subset");
	}
}   // namespace

int main()
{
	testListOptions();
	testChoices();
	testDefaults();
	testKeptChoice();
	testGridSetting();
	testReset();
	testOwnViewAndConfiguration();
	testStyles();
	testGridSizeChoices();
	testSubsetOrder();

	if (failures != 0)
	{
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("OK: the same as the C++ code\n");
	return 0;
}
