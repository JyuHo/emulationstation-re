// Compares the residual rules of es-app ported to Rust with the C++ behaviour they replace, on
// synthetic models: custom features, filter summary, metadata import, random playlist, language
// parser preparation, emulator rules, content files, network batteries and launch selection.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <unistd.h>

namespace
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20270101);
	size_t failures = 0;

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 30)
			std::fprintf(stderr, "FAIL %s\n", what.c_str());
	}

	size_t below(size_t count)
	{
		return count == 0 ? 0 : generator() % count;
	}

	template <typename T>
	const T& pick(const std::vector<T>& values)
	{
		return values[below(values.size())];
	}

	std::string randomText(size_t most, bool allowNul = true)
	{
		static const std::string alphabet = "abcXYZ019 _-./()[]\xc3\xa9\xff\xfe";
		std::string out;
		for (size_t count = below(most + 1); count > 0; --count)
			out.push_back(allowNul && below(23) == 0 ? '\0' : alphabet[below(alphabet.size())]);
		return out;
	}

	std::string bytesAt(const std::string& value, const std::string& name)
	{
		return name + " bytes=" + std::to_string(value.size());
	}

	// ================= Custom features =================

	struct OldFeature
	{
		std::string required;
		int32_t order = 0;
		std::string token;
		std::vector<std::pair<std::string, std::string>> choices;
	};

	bool oldIsAvailable(const OldFeature& feature, const std::map<std::string, std::string>& settings)
	{
		if (feature.required.empty())
			return true;
		auto found = settings.find(feature.required);
		return found != settings.cend() && !found->second.empty();
	}

	std::vector<std::pair<std::string, std::string>> oldAvailableChoices(const OldFeature& feature, const std::map<std::string, std::string>& settings)
	{
		if (feature.required.empty())
			return feature.choices;

		auto found = settings.find(feature.required);
		const std::string value = found == settings.cend() ? std::string() : found->second;
		std::vector<std::string> supported;
		size_t end = value.find('\0');
		if (end == std::string::npos)
			end = value.size();
		for (size_t at = 0; at < end;)
		{
			size_t next = value.find(' ', at);
			if (next == std::string::npos || next > end)
				next = end;
			if (next > at)
				supported.push_back(value.substr(at, next - at));
			at = next + 1;
		}

		std::vector<std::pair<std::string, std::string>> ret;
		for (const auto& choice : feature.choices)
			if (std::find(supported.cbegin(), supported.cend(), choice.second) != supported.cend())
				ret.push_back(choice);
		return ret;
	}

	bool oldHasFeature(const std::vector<OldFeature>& features, const std::string& name, bool global)
	{
		for (const OldFeature& feature : features)
		{
			const std::string& value = feature.token;
			if (value == name)
				return true;
			if (global && value.size() == name.size() + 7 && value.compare(0, 7, "global.") == 0 && value.compare(7, std::string::npos, name) == 0)
				return true;
		}
		return false;
	}

	std::vector<size_t> oldSortedPlaces(const std::vector<int32_t>& orders)
	{
		std::vector<size_t> places(orders.size());
		for (size_t i = 0; i < places.size(); ++i)
			places[i] = i;
		std::stable_sort(places.begin(), places.end(), [&](size_t left, size_t right)
		    { return orders[left] < orders[right]; });
		return places;
	}

	struct FeatureSettingsContext
	{
		std::map<std::string, std::string> values;
		int calls = 0;
	};

	void settingGet(void* context, EsText key, void* out, EsAppend appendText)
	{
		FeatureSettingsContext* settings = static_cast<FeatureSettingsContext*>(context);
		settings->calls++;
		auto found = settings->values.find(text(key));
		if (found != settings->values.end())
			appendText(out, reinterpret_cast<const uint8_t*>(found->second.data()), found->second.size());
	}

	void addCustomChoice(void* out, EsText name, EsText value)
	{
		static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->push_back({ text(name), text(value) });
	}

	void testCustomFeatures()
	{
		// Without a required setting, the settings are not asked for, and all choices are given.
		{
			OldFeature free{ "", 0, "free", { { "One", "1" }, { "Two", "2" } } };
			FeatureSettingsContext context;
			EsCustomFeatureSettingsHost host = { &context, settingGet };
			check(es_custom_feature_available(view(free.required), &host) == oldIsAvailable(free, context.values), "free available");
			check(context.calls == 0, "free availability asks no setting");

			std::vector<EsCustomFeatureChoiceView> choices;
			for (const auto& choice : free.choices)
				choices.push_back({ view(choice.first), view(choice.second) });
			std::vector<std::pair<std::string, std::string>> got;
			es_custom_feature_choices(view(free.required), choices.data(), choices.size(), &host, &got, addCustomChoice);
			check(got == oldAvailableChoices(free, context.values), "free choices");
			check(context.calls == 0, "free choices ask no setting");
		}

		for (int iteration = 0; iteration < 20000; ++iteration)
		{
			FeatureSettingsContext context;
			for (const char* key : { "Scale", "Mode", "Missing", "Empty" })
				if (below(3) != 0)
					context.values[key] = randomText(8);
			context.values["Empty"] = "";

			std::vector<OldFeature> features;
			for (size_t count = below(6); count > 0; --count)
			{
				OldFeature feature;
				feature.required = pick<std::string>({ "", "Scale", "Mode", "Missing", "Empty", randomText(4, false) });
				feature.order = static_cast<int32_t>(below(7)) - 3;
				feature.token = randomText(6);
				for (size_t choices = below(5); choices > 0; --choices)
					feature.choices.push_back({ randomText(5), randomText(4) });

				EsCustomFeatureSettingsHost host = { &context, settingGet };
				const int before = context.calls;
				const bool available = es_custom_feature_available(view(feature.required), &host);
				check(available == oldIsAvailable(feature, context.values), "available " + std::to_string(iteration));
				check(context.calls - before == (feature.required.empty() ? 0 : 1), "available setting calls");

				std::vector<EsCustomFeatureChoiceView> choiceViews;
				for (const auto& choice : feature.choices)
					choiceViews.push_back({ view(choice.first), view(choice.second) });
				std::vector<std::pair<std::string, std::string>> got;
				const int beforeChoices = context.calls;
				es_custom_feature_choices(view(feature.required), choiceViews.data(), choiceViews.size(), &host, &got, addCustomChoice);
				const auto expected = oldAvailableChoices(feature, context.values);
				check(got == expected, "choices " + std::to_string(iteration) + " " + bytesAt(feature.required, "required"));
				check(context.calls - beforeChoices == (feature.required.empty() ? 0 : 1), "choices setting calls");
				features.push_back(std::move(feature));
			}

			std::vector<EsText> valueViews;
			std::vector<std::string> names;
			for (const OldFeature& feature : features)
			{
				valueViews.push_back(view(feature.token));
				names.push_back(feature.token);
				names.push_back("global." + feature.token);
				names.push_back("global.");
				names.push_back("");
			}
			names.push_back("global.");
			for (const std::string& name : names)
			{
				for (bool global : { false, true })
				{
					const bool expected = oldHasFeature(features, name, global);
					const bool got = es_custom_features_has({ valueViews.data(), valueViews.size() }, view(name), global);
					check(got == expected, "has feature " + name + (global ? " global" : ""));
				}
			}

			std::vector<int32_t> orders;
			for (const OldFeature& feature : features)
				orders.push_back(feature.order);
			std::vector<size_t> places(orders.size());
			es_custom_features_sorted_places(orders.data(), orders.size(), places.data());
			check(places == oldSortedPlaces(orders), "sorted places " + std::to_string(iteration));
			for (size_t i = 0; i < places.size(); ++i)
				check(places[i] < features.size(), "place range");
		}
	}

	// ================= Filters =================

	struct ByteLess
	{
		bool operator()(const std::string& left, const std::string& right) const
		{
			return std::lexicographical_compare(
			    reinterpret_cast<const unsigned char*>(left.data()), reinterpret_cast<const unsigned char*>(left.data()) + left.size(),
			    reinterpret_cast<const unsigned char*>(right.data()), reinterpret_cast<const unsigned char*>(right.data()) + right.size());
		}
	};

	const std::vector<int> FILTER_NUMBERS = { -1, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };

	struct OldDisplayState
	{
		std::string text;
		std::set<int> active;
		std::map<int, std::set<std::string, ByteLess>> chosen;
	};

	std::string oldDisplayLabel(const OldDisplayState& state, bool includeText, const std::string& searchLabel,
	    const std::vector<std::pair<int, std::string>>& decls, const std::function<std::optional<std::string>(const std::string&)>& genreName)
	{
		std::string info;
		if (includeText && !state.text.empty())
			info = searchLabel + " : " + state.text;

		for (const auto& [number, label] : decls)
		{
			if (state.active.count(number) == 0)
				continue;
			auto found = state.chosen.find(number);
			if (found == state.chosen.cend())
				continue;

			std::string items;
			for (const std::string& item : found->second)
			{
				if (item.empty())
					continue;
				std::string shown = item;
				if (number == 1)
				{
					std::optional<std::string> localized = genreName(item);
					if (localized)
						shown = *localized;
				}
				items += (items.empty() ? "" : ", ") + shown;
			}
			if (!items.empty())
				info += (info.empty() ? "" : ", ") + label + " : " + items;
		}
		return info;
	}

	bool testGenreName(void* context, EsText id, void* out, EsAppend appendText)
	{
		const auto* names = static_cast<const std::map<std::string, std::string>*>(context);
		auto found = names->find(text(id));
		if (found == names->cend())
			return false;
		appendText(out, reinterpret_cast<const uint8_t*>(found->second.data()), found->second.size());
		return true;
	}

	struct UiModeContext
	{
		bool forceDisable = false;
		bool kid = false;
		int forceCalls = 0;
		int kidCalls = 0;
	};

	bool uiModeForce(void* context)
	{
		UiModeContext* state = static_cast<UiModeContext*>(context);
		state->forceCalls++;
		return state->forceDisable;
	}

	bool uiModeKid(void* context)
	{
		UiModeContext* state = static_cast<UiModeContext*>(context);
		state->kidCalls++;
		return state->kid;
	}

	std::vector<std::string> filterValues(EsFilters* filters, int filter, bool chosen)
	{
		std::vector<std::string> values;
		es_filters_values(filters, filter, chosen, &values, addItem);
		return values;
	}

	void chooseFilter(EsFilters* filters, int filter, const std::vector<std::string>& values)
	{
		std::vector<EsText> texts;
		for (const std::string& value : values)
			texts.push_back(view(value));
		es_filters_choose(filters, filter, { texts.data(), texts.size() });
	}

	struct GenresFile
	{
		std::string path;
		~GenresFile()
		{
			std::remove(path.c_str());
		}
	};

	GenresFile writeGenresFile()
	{
		const std::string path = (std::filesystem::temp_directory_path() / ("es-app-custom-filters-genres-" + std::to_string(static_cast<long long>(getpid())) + ".xml")).string();
		std::ofstream out(path, std::ios::binary);
		out << "<genres>"
		       "<genre><id>1</id><nom_en>Action</nom_en><nom_fr>Action_fr</nom_fr><nom_de>Action_de</nom_de></genre>"
		       "<genre><id>2</id><parent>1</parent><nom_en>Platform</nom_en><nom_fr>Plateforme</nom_fr></genre>"
		       "</genres>";
		return { path };
	}

	void testFilters()
	{
		const GenresFile genresFile = writeGenresFile();
		std::string error;
		EsGenres* genres = es_genres_open(view(genresFile.path), nullptr, [](void*, const EsGenre*) {}, &error, append);
		check(genres != nullptr && error.empty(), "genres file " + error);

		std::unique_ptr<EsFilters, void (*)(EsFilters*)> filters(es_filters_new(), es_filters_close);
		std::vector<std::string> tags = { "LIKED", "SLOW", "" };
		std::vector<EsText> tagViews;
		for (const std::string& tag : tags)
			tagViews.push_back(view(tag));
		es_filters_reset(filters.get(), { tagViews.data(), tagViews.size() }, true);

		EsMetadata* metadata = es_metadata_new();
		const std::string home = "/home";
		for (const auto& [id, value] : std::vector<std::pair<size_t, std::string>>{ { 39, "1,2" }, { 40, "Action" }, { 24, "en,fr" }, { 25, "eu,us" }, { 10, "19940321T000000" }, { 12, "Nintendo" }, { 11, "HAL" }, { 9, "0.75" }, { 15, "1-2" } })
			es_metadata_set(metadata, id, view(value), nullptr, view(home));
		es_filters_index(filters.get(), metadata, genres, false);

		std::map<int, std::vector<std::string>> known;
		for (int number : FILTER_NUMBERS)
			known[number] = filterValues(filters.get(), number, false);

		std::vector<std::string> labels;
		std::map<int, std::string> labelOf;
		for (int number : FILTER_NUMBERS)
		{
			labelOf[number] = "LBL:" + std::to_string(number);
			labels.push_back(labelOf[number]);
		}
		std::vector<EsFilterDisplayDecl> declViews;
		for (size_t i = 0; i < FILTER_NUMBERS.size(); ++i)
			declViews.push_back({ FILTER_NUMBERS[i], view(labels[i]) });

		const std::map<std::string, std::string> localizedGenres = { { "1", "Action_TR" }, { "2", "Plateforme_TR" } };
		const auto genreName = [&](const std::string& id) -> std::optional<std::string>
		{
			auto found = localizedGenres.find(id);
			return found == localizedGenres.cend() ? std::nullopt : std::optional<std::string>(found->second);
		};

		std::vector<std::pair<int, std::string>> decls;
		for (int number : FILTER_NUMBERS)
			decls.push_back({ number, labelOf[number] });

		const std::string searchLabel = "RECHERCHE";
		const auto display = [&](bool includeText, const OldDisplayState& state)
		{
			std::string got;
			es_filters_display_label(filters.get(), includeText, view(searchLabel), declViews.data(), declViews.size(),
			    const_cast<std::map<std::string, std::string>*>(&localizedGenres), testGenreName, &got, append);
			const std::string expected = oldDisplayLabel(state, includeText, searchLabel, decls, genreName);
			check(got == expected, "display label: got [" + got + "] expected [" + expected + "]");
		};

		// Deterministic summary with the search, a genre and several kinds of values.
		OldDisplayState state;
		state.text = "zelda";
		const auto activate = [&](int number, const std::vector<std::string>& values)
		{
			chooseFilter(filters.get(), number, values);
			if (!values.empty())
				state.active.insert(number);
			else
				state.active.erase(number);
			std::set<std::string, ByteLess> kept;
			for (const std::string& value : values)
				if (std::find(known[number].cbegin(), known[number].cend(), value) != known[number].cend())
					kept.insert(value);
			state.chosen[number] = kept;
		};
		activate(4, { "SLOW", "LIKED" });
		activate(7, { "TRUE" });
		activate(1, { "2" });
		activate(5, { "4 STARS" });
		activate(2, { "ACTION" });
		activate(10, { "FR" });
		es_filters_set_text(filters.get(), view(state.text), false);
		display(true, state);
		display(false, state);
		state.text.clear();
		es_filters_set_text(filters.get(), view(state.text), false);
		display(true, state);

		// An active filter without any chosen value is shown by nothing.
		activate(3, {});
		activate(4, { "UNKNOWN" });
		display(false, state);

		// Randomized summaries on the same known values.
		for (int iteration = 0; iteration < 800; ++iteration)
		{
			es_filters_clear(filters.get());
			OldDisplayState model;
			model.text = randomText(8);
			es_filters_set_text(filters.get(), view(model.text), below(2) == 0);

			for (int number : FILTER_NUMBERS)
			{
				std::vector<std::string> requested;
				for (size_t count = below(4); count > 0; --count)
				{
					if (below(4) == 0)
						requested.push_back("UNKNOWN_" + std::to_string(below(100)));
					else
						requested.push_back(pick(known[number]));
				}
				chooseFilter(filters.get(), number, requested);
				if (!requested.empty())
					model.active.insert(number);
				std::set<std::string, ByteLess> kept;
				for (const std::string& value : requested)
					if (std::find(known[number].cbegin(), known[number].cend(), value) != known[number].cend())
						kept.insert(value);
				model.chosen[number] = kept;
			}
			display(below(2) == 0, model);
		}

		// UI mode filter: checks are short-circuited and the kid filter is set.
		for (bool forceDisable : { false, true })
		{
			for (bool kid : { false, true })
			{
				std::unique_ptr<EsFilters, void (*)(EsFilters*)> ui(es_filters_new(), es_filters_close);
				std::vector<EsText> views;
				for (const std::string& tag : tags)
					views.push_back(view(tag));
				es_filters_reset(ui.get(), { views.data(), views.size() }, false);

				UiModeContext context{ forceDisable, kid };
				EsFilterUiModeHost host = { &context, uiModeForce, uiModeKid };
				es_filters_apply_ui_mode(ui.get(), &host);

				check(context.forceCalls == 1, "force disable called once");
				check(context.kidCalls == (forceDisable ? 0 : 1), "kid check short-circuited");
				const bool expectedActive = !forceDisable && kid;
				check(es_filters_is_active(ui.get(), 7) == expectedActive, "kid filter active");
				std::vector<std::string> expectedChosen;
				if (expectedActive)
					expectedChosen = { "TRUE" };
				check(filterValues(ui.get(), 7, true) == expectedChosen, "kid filter chosen");
			}
		}

		// The same on a filter index without known values: the filter is active, without a chosen value.
		{
			std::unique_ptr<EsFilters, void (*)(EsFilters*)> ui(es_filters_new(), es_filters_close);
			UiModeContext context{ false, true };
			EsFilterUiModeHost host = { &context, uiModeForce, uiModeKid };
			es_filters_apply_ui_mode(ui.get(), &host);
			check(es_filters_is_active(ui.get(), 7), "kid filter active without known values");
			check(filterValues(ui.get(), 7, true).empty(), "kid filter chosen without known values");
		}

		es_metadata_close(metadata);
		if (genres != nullptr)
			es_genres_close(genres);
	}

	// ================= Metadata import and fallbacks =================

	constexpr int OLD_IMAGE = 5;
	constexpr int OLD_VIDEO = 6;
	constexpr int OLD_MARQUEE = 7;
	constexpr int OLD_THUMBNAIL = 8;
	constexpr int OLD_FANART = 26;
	constexpr int OLD_TITLESHOT = 27;
	constexpr int OLD_MAP = 29;
	constexpr int OLD_MANUAL = 30;
	constexpr int OLD_BOXBACK = 37;

	struct OldScraperSettings
	{
		std::map<std::string, std::string> strings;
		std::map<std::string, bool> bools;
	};

	uint64_t oldSkippedMedias(const OldScraperSettings& settings)
	{
		auto getString = [&](const char* key)
		{
			auto found = settings.strings.find(key);
			return found == settings.strings.cend() ? std::string() : found->second;
		};
		auto getBool = [&](const char* key)
		{
			auto found = settings.bools.find(key);
			return found != settings.bools.cend() && found->second;
		};
		if (getString("Scraper") != "ScreenScraper")
			return 0;
		uint64_t skipped = 0;
		auto skipUnless = [&](bool wanted, int id)
		{
			if (!wanted)
				skipped |= uint64_t{ 1 } << id;
		};
		skipUnless(!getString("ScrapperImageSrc").empty(), OLD_IMAGE);
		skipUnless(!getString("ScrapperThumbSrc").empty(), OLD_THUMBNAIL);
		skipUnless(!getString("ScrapperLogoSrc").empty(), OLD_MARQUEE);
		skipUnless(getBool("ScrapeVideos"), OLD_VIDEO);
		skipUnless(getBool("ScrapeFanart"), OLD_FANART);
		skipUnless(getBool("ScrapeBoxBack"), OLD_BOXBACK);
		skipUnless(getBool("ScrapeTitleShot"), OLD_TITLESHOT);
		skipUnless(getBool("ScrapeMap"), OLD_MAP);
		skipUnless(getBool("ScrapeManual"), OLD_MANUAL);
		return skipped;
	}

	struct ScraperHostContext
	{
		OldScraperSettings settings;
		std::vector<std::string> calls;
	};

	void scraperString(void* context, EsText key, void* out, EsAppend appendText)
	{
		ScraperHostContext* host = static_cast<ScraperHostContext*>(context);
		const std::string name = text(key);
		host->calls.push_back(name);
		auto found = host->settings.strings.find(name);
		if (found != host->settings.strings.cend())
			appendText(out, reinterpret_cast<const uint8_t*>(found->second.data()), found->second.size());
	}

	bool scraperBool(void* context, EsText key)
	{
		ScraperHostContext* host = static_cast<ScraperHostContext*>(context);
		const std::string name = text(key);
		host->calls.push_back(name);
		auto found = host->settings.bools.find(name);
		return found != host->settings.bools.cend() && found->second;
	}

	struct SortNameContext
	{
		std::string name;
		int calls = 0;
	};

	void sortNameAdd(void* context, void* out, EsAppend appendText)
	{
		SortNameContext* state = static_cast<SortNameContext*>(context);
		state->calls++;
		appendText(out, reinterpret_cast<const uint8_t*>(state->name.data()), state->name.size());
	}

	void testMetadata()
	{
		const std::vector<const char*> stringKeys = { "Scraper", "ScrapperImageSrc", "ScrapperThumbSrc", "ScrapperLogoSrc" };
		const std::vector<const char*> boolKeys = { "ScrapeVideos", "ScrapeFanart", "ScrapeBoxBack", "ScrapeTitleShot", "ScrapeMap", "ScrapeManual" };

		for (int iteration = 0; iteration < 5000; ++iteration)
		{
			ScraperHostContext context;
			if (below(4) != 0)
				context.settings.strings["Scraper"] = pick<std::string>({ "ScreenScraper", "ScreenScraper", "TheGamesDB", "ArcadeDB" });
			for (const char* key : stringKeys)
				if (below(3) != 0 && context.settings.strings.find(key) == context.settings.strings.cend())
					context.settings.strings[key] = below(3) == 0 ? "" : randomText(5);
			for (const char* key : boolKeys)
				if (below(3) != 0)
					context.settings.bools[key] = below(2) == 0;
			if (below(5) == 0)
				context.settings.strings["Scraper"] = "ScreenScraper";

			EsScraperSettingsHost host = { &context, scraperString, scraperBool };
			const uint64_t got = es_metadata_skipped_scraped_medias(&host);
			const uint64_t expected = oldSkippedMedias(context.settings);
			check(got == expected, "skipped medias " + std::to_string(iteration));
			auto scraper = context.settings.strings.find("Scraper");
			const std::string scraperName = scraper == context.settings.strings.cend() ? std::string() : scraper->second;
			if (scraperName != "ScreenScraper")
				check(context.calls.size() == 1 && context.calls[0] == "Scraper", "only Scraper read for another scraper");
			else
				check(context.calls.size() == 10, "ten ScreenScraper settings read");
		}

		// Genre and sort name fallbacks.
		const std::vector<std::string> values = { "", "x", "Action", "Action / Platform", "\xff\xfe", "a\0b" };
		const std::string home;
		for (int iteration = 0; iteration < 5000; ++iteration)
		{
			EsMetadata* fields = es_metadata_new();
			const std::string pickedGenre = pick(values);
			const std::string pickedSort = pick(values);
			const bool hasGenre = below(3) != 0;
			const bool hasSort = below(3) != 0;
			if (hasGenre)
				es_metadata_set(fields, 13, view(pickedGenre), nullptr, view(home));
			if (hasSort)
				es_metadata_set(fields, 1, view(pickedSort), nullptr, view(home));
			const std::string storedGenre = hasGenre ? pickedGenre : std::string();
			const std::string storedSort = hasSort ? pickedSort : std::string();

			const std::string resolved = pick(values);
			std::string gotGenre;
			es_metadata_genre_with_fallback(fields, view(resolved), &gotGenre, append);
			const std::string expectedGenre = resolved.empty() ? storedGenre : resolved;
			check(gotGenre == expectedGenre, "genre fallback " + std::to_string(iteration));

			SortNameContext sortContext{ pick(values) };
			std::string gotSort;
			es_metadata_sort_name(fields, &sortContext, sortNameAdd, &gotSort, append);
			const std::string expectedSort = storedSort.empty() ? sortContext.name : storedSort;
			check(gotSort == expectedSort, "sort name fallback " + std::to_string(iteration));
			check(sortContext.calls == (storedSort.empty() ? 1 : 0), "sort name callback calls");
			es_metadata_close(fields);
		}
	}

	// ================= Random playlist =================

	struct OldMedia
	{
		std::array<std::string, 6> paths;

		const std::string& at(uint8_t kind) const
		{
			return paths[kind < paths.size() ? kind : 0];
		}
	};

	std::vector<std::string> oldPlaylistPaths(uint8_t kind, const std::vector<OldMedia>& files)
	{
		std::vector<std::string> paths;
		for (const OldMedia& file : files)
			if (!file.at(kind).empty())
				paths.push_back(file.at(kind));
		if (kind == 3 && paths.empty())
			for (const OldMedia& file : files)
				if (!file.paths[1].empty())
					paths.push_back(file.paths[1]);
		return paths;
	}

	struct PlaylistContext
	{
		const std::vector<OldMedia>* files = nullptr;
	};

	size_t playlistCount(void* context)
	{
		return static_cast<PlaylistContext*>(context)->files->size();
	}

	void playlistMedia(void* context, size_t file, uint8_t kind, void* out, EsAppend appendText)
	{
		const auto& files = *static_cast<PlaylistContext*>(context)->files;
		if (file >= files.size())
			return;
		const std::string& path = files[file].at(kind);
		appendText(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
	}

	struct ExistsContext
	{
		std::set<std::string, ByteLess> existing;
	};

	bool pathExists(void* context, EsText path)
	{
		return static_cast<ExistsContext*>(context)->existing.count(text(path)) > 0;
	}

	void testRandomPlaylist()
	{
		for (int iteration = 0; iteration < 3000; ++iteration)
		{
			std::vector<OldMedia> files;
			for (size_t count = below(7); count > 0; --count)
			{
				OldMedia media;
				for (auto& path : media.paths)
					if (below(3) != 0)
						path = randomText(7);
				files.push_back(std::move(media));
			}
			PlaylistContext context{ &files };
			EsRandomPlaylistMediaHost host = { &context, playlistCount, playlistMedia };
			for (uint8_t kind = 0; kind < 6; ++kind)
			{
				std::vector<std::string> got;
				es_random_playlist_paths(kind, &host, &got, addItem);
				check(got == oldPlaylistPaths(kind, files), "playlist paths " + std::to_string(iteration) + " kind " + std::to_string(kind));
			}

			// Selection of a path that exists, wrapping around, with an index check.
			std::vector<std::string> paths;
			for (size_t count = below(5); count > 0; --count)
				if (below(4) != 0)
					paths.push_back(randomText(7));
			std::vector<EsText> views;
			for (const std::string& path : paths)
				views.push_back(view(path));
			ExistsContext exists;
			for (const std::string& path : paths)
				if (below(3) == 0)
					exists.existing.insert(path);
			const int32_t index = static_cast<int32_t>(below(static_cast<size_t>(paths.size() + 3))) - 2;
			const int32_t got = es_random_playlist_choose({ views.data(), views.size() }, index, &exists, pathExists);
			int32_t expected = -1;
			if (index >= 0 && static_cast<size_t>(index) < paths.size())
				for (size_t offset = 0; offset < paths.size(); ++offset)
				{
					const size_t place = (static_cast<size_t>(index) + offset) % paths.size();
					if (exists.existing.count(paths[place]) > 0)
					{
						expected = static_cast<int32_t>(place);
						break;
					}
				}
			check(got == expected, "playlist choose " + std::to_string(iteration) + " index " + std::to_string(index));
		}
	}

	// ================= Language parser =================

	std::string oldLower(std::string value)
	{
		const size_t length = es_text_lower(reinterpret_cast<uint8_t*>(value.data()), value.size());
		value.resize(length);
		return value;
	}

	std::optional<std::string> oldPrepareName(const std::string& rom, bool imageViewer, bool arcadeOrNeogeo,
	    const std::function<std::string(const std::string&)>& realName)
	{
		if (rom.empty() || imageViewer)
			return std::nullopt;
		std::string fileName = oldLower(text(es_path_file_name(view(rom))));
		if (arcadeOrNeogeo && fileName.find("j.zip") == std::string::npos)
		{
			const std::string real = oldLower(realName(text(es_path_stem(view(rom)))));
			if (!real.empty() && real.find('(') != std::string::npos)
				fileName = real;
		}
		return fileName;
	}

	struct RealNameContext
	{
		std::map<std::string, std::string> names;
		int calls = 0;
	};

	void realNameGet(void* context, EsText stem, void* out, EsAppend appendText)
	{
		RealNameContext* state = static_cast<RealNameContext*>(context);
		state->calls++;
		auto found = state->names.find(text(stem));
		if (found != state->names.cend())
			appendText(out, reinterpret_cast<const uint8_t*>(found->second.data()), found->second.size());
	}

	void testLanguage()
	{
		for (int iteration = 0; iteration < 5000; ++iteration)
		{
			RealNameContext context;
			for (const char* stem : { "sf2", "sf2j", "no_paren", "empty", "Game" })
				if (below(2) == 0)
					context.names[stem] = pick<std::string>({ "Street Fighter (World)", "No Parenthesis", "", "Some (Europe) (En)", "lower (x)" });

			const std::string rom = pick<std::string>({
			    "",
			    "/roms/snes/Game (USA).zip",
			    "/roms/mame/sf2.zip",
			    "/roms/mame/sf2j.zip",
			    "/roms/mame/SF2.ZIP",
			    "/roms/mame/no_paren.zip",
			    "/roms/mame/empty.zip",
			    "/roms/j.zip/sf2.zip",
			    "/roms/snes/Game (Europe).ZIP",
			    "C:\\roms\\mame\\Game (Japan).7z",
			    "/a/" + randomText(6) + ".zip",
			});
			const bool imageViewer = below(3) == 0;
			const bool arcade = below(2) == 0;

			std::string got;
			const bool found = es_language_prepare_name(view(rom), imageViewer, arcade, &context, realNameGet, &got, append);
			const auto expected = oldPrepareName(rom, imageViewer, arcade, [&](const std::string& stem)
			    {
				    auto found = context.names.find(stem);
				    return found == context.names.cend() ? std::string() : found->second; });
			check(found == expected.has_value(), "prepare found " + std::to_string(iteration));
			if (expected)
				check(got == *expected, "prepare name " + got + " vs " + *expected);
			else
				check(context.calls == 0, "no real name lookup when skipped");

			// Skip conditions of detectLanguageAndRegion.
			EsMetadata* fields = es_metadata_new();
			const std::string language = pick<std::string>({ "", "", "en" });
			const std::string region = pick<std::string>({ "", "", "us" });
			const std::string home;
			if (!language.empty())
				es_metadata_set(fields, 24, view(language), nullptr, view(home));
			if (!region.empty())
				es_metadata_set(fields, 25, view(region), nullptr, view(home));
			for (bool overwrite : { false, true })
			{
				for (bool collection : { false, true })
				{
					for (bool folder : { false, true })
					{
						bool expectedDetect = true;
						if (!overwrite && (!language.empty() || !region.empty()))
							expectedDetect = false;
						if (collection || folder)
							expectedDetect = false;
						const bool detect = es_language_should_detect(overwrite, fields, collection, folder);
						check(detect == expectedDetect, "detect language skip");
					}
				}
			}
			es_metadata_close(fields);
		}

		check(es_language_should_detect(false, nullptr, false, false), "null metadata has no language");
		check(!es_language_should_detect(false, nullptr, true, false), "null metadata collection");
	}

	// ================= Emulator rules =================

	struct OldCoreExtensions
	{
		std::string name;
		std::vector<std::string> incompatible;
	};

	struct OldEmulatorExtensions
	{
		std::string name;
		std::vector<std::string> incompatible;
		std::vector<OldCoreExtensions> cores;
	};

	bool oldExtensionCompatible(const std::string& path, const std::string& emulator, const std::string& core,
	    const std::vector<OldEmulatorExtensions>& emulators)
	{
		const std::string extension = oldLower(text(es_path_extension(view(path), true)));
		for (const OldEmulatorExtensions& found : emulators)
		{
			if (found.name != emulator)
				continue;
			if (std::find(found.incompatible.cbegin(), found.incompatible.cend(), extension) != found.incompatible.cend())
				return false;
			for (const OldCoreExtensions& candidate : found.cores)
				if (candidate.name == core)
					return std::find(candidate.incompatible.cbegin(), candidate.incompatible.cend(), extension) == candidate.incompatible.cend();
			break;
		}
		return true;
	}

	bool callNewExtensionCompatible(const std::string& path, const std::string& emulator, const std::string& core,
	    const std::vector<OldEmulatorExtensions>& emulators)
	{
		std::vector<std::vector<EsText>> emulatorIncompatible(emulators.size());
		std::vector<std::vector<std::vector<EsText>>> coreIncompatible(emulators.size());
		std::vector<std::vector<EsAppCoreExtensions>> coreViews(emulators.size());
		for (size_t i = 0; i < emulators.size(); ++i)
		{
			for (const std::string& value : emulators[i].incompatible)
				emulatorIncompatible[i].push_back(view(value));
			coreIncompatible[i].resize(emulators[i].cores.size());
			coreViews[i].reserve(emulators[i].cores.size());
			for (size_t j = 0; j < emulators[i].cores.size(); ++j)
			{
				for (const std::string& value : emulators[i].cores[j].incompatible)
					coreIncompatible[i][j].push_back(view(value));
				coreViews[i].push_back({ view(emulators[i].cores[j].name), { coreIncompatible[i][j].data(), coreIncompatible[i][j].size() } });
			}
		}
		std::vector<EsAppEmulatorExtensions> views;
		views.reserve(emulators.size());
		for (size_t i = 0; i < emulators.size(); ++i)
			views.push_back({ view(emulators[i].name), { emulatorIncompatible[i].data(), emulatorIncompatible[i].size() }, coreViews[i].data(), coreViews[i].size() });
		return es_game_extension_compatible(view(path), view(emulator), view(core), views.data(), views.size());
	}

	void testEmulatorRules()
	{
		// The NetPlay marker in a launch command.
		for (int iteration = 0; iteration < 3000; ++iteration)
		{
			const std::string command = pick<std::string>({ "", "%NETPLAY%", "x %NETPLAY% y", "%NETPLAY", "netplay", "a\0%NETPLAY%" }) + randomText(5);
			const bool expected = command.find("%NETPLAY%") != std::string::npos;
			check(es_game_command_has_netplay(view(command)) == expected, "command has netplay " + std::to_string(iteration));
		}

		// Extensions accepted by an emulator and its cores.
		const std::vector<std::string> extensionValues = { ".zip", ".smc", ".cue", ".bin", "", ".ZIP", randomText(4, false) };
		for (int iteration = 0; iteration < 4000; ++iteration)
		{
			std::vector<OldEmulatorExtensions> emulators;
			for (size_t count = below(4); count > 0; --count)
			{
				OldEmulatorExtensions emulator;
				emulator.name = pick<std::string>({ "mame", "libretro", "emu", "" });
				for (size_t values = below(3); values > 0; --values)
					emulator.incompatible.push_back(pick(extensionValues));
				for (size_t cores = below(4); cores > 0; --cores)
				{
					OldCoreExtensions core;
					core.name = pick<std::string>({ "core", "fbneo", "mame", "" });
					for (size_t values = below(3); values > 0; --values)
						core.incompatible.push_back(pick(extensionValues));
					emulator.cores.push_back(std::move(core));
				}
				emulators.push_back(std::move(emulator));
			}
			const std::string path = pick<std::string>({ "/roms/game.SMC", "/roms/game.zip", "/roms/game", "/a/b.cue", "/roms/.x/y", "/roms/" + randomText(5) });
			const std::string emulator = pick<std::string>({ "mame", "libretro", "emu", "gone", "" });
			const std::string core = pick<std::string>({ "core", "fbneo", "mame", "gone", "" });
			const bool expected = oldExtensionCompatible(path, emulator, core, emulators);
			const bool got = callNewExtensionCompatible(path, emulator, core, emulators);
			check(got == expected, "extension compatible " + std::to_string(iteration) + " " + path + " " + emulator + "/" + core);
		}

		// Choice of an emulator or of a core.
		for (int iteration = 0; iteration < 5000; ++iteration)
		{
			const bool collection = below(4) == 0;
			const bool ignores = below(4) == 0;
			std::vector<size_t> cores;
			for (size_t count = below(5); count > 0; --count)
				cores.push_back(below(4));
			std::vector<EsAppEmulatorCores> views;
			for (size_t count : cores)
				views.push_back({ count });
			bool expected = false;
			if (!collection && !ignores)
			{
				int ec = 0;
				int cc = 0;
				for (size_t count : cores)
				{
					ec++;
					cc += static_cast<int>(count);
				}
				expected = ec > 1 || cc > 1;
			}
			check(es_emulators_has_selection(collection, ignores, views.data(), views.size()) == expected, "emulator selection " + std::to_string(iteration));
		}

		// Platforms whose archives do not extract hashes.
		const std::vector<uint32_t> excluded = { 6, 27, 119, 87, 52, 84, 92 };
		for (int iteration = 0; iteration < 3000; ++iteration)
		{
			std::vector<uint32_t> platforms;
			for (size_t count = below(5); count > 0; --count)
				platforms.push_back(below(3) == 0 ? pick(excluded) : static_cast<uint32_t>(below(170)));
			const bool expected = std::find_first_of(platforms.cbegin(), platforms.cend(), excluded.cbegin(), excluded.cend()) == platforms.cend();
			check(es_platforms_extract_hashes(platforms.data(), platforms.size()) == expected, "extract hashes " + std::to_string(iteration));
		}
	}

	// ================= Content files =================

	bool oldHasContentFiles(const std::string& path, bool isSource, const std::vector<std::string>& extensions)
	{
		if (path.empty() || !isSource)
			return false;
		const std::string extension = oldLower(text(es_path_extension(view(path), true)));
		const bool names = extension == ".m3u" || extension == ".cue" || extension == ".ccd" || extension == ".gdi";
		if (!names)
			return false;
		return std::find(extensions.cbegin(), extensions.cend(), extension) != extensions.cend() && extensions.size() > 1;
	}

	void testContentFiles()
	{
		for (int iteration = 0; iteration < 4000; ++iteration)
		{
			const std::string path = pick<std::string>({ "", "/roms/game.CUE", "/roms/game.cue", "/roms/game.m3u", "/roms/game.ccd", "/roms/game.gdi", "/roms/game.iso", "/a/.cue/g", "/a/dir.with.dot/g.M3U", "/roms/" + randomText(5) });
			const bool isSource = below(3) != 0;
			std::vector<std::string> extensions;
			for (const char* value : { ".cue", ".m3u", ".ccd", ".gdi", ".bin", ".iso" })
				if (below(2) == 0)
					extensions.push_back(value);
			std::vector<EsText> views;
			for (const std::string& extension : extensions)
				views.push_back(view(extension));
			const bool got = es_file_has_content_files(view(path), isSource, { views.data(), views.size() });
			check(got == oldHasContentFiles(path, isSource, extensions), "content files " + std::to_string(iteration) + " " + path);
		}
	}

	// ================= Network pads =================

	struct OldPad
	{
		int32_t id = 0;
		std::string name, device, status, path;
		int32_t battery = 0;
	};

	bool oldPadsChanged(const std::vector<OldPad>& oldPads, std::vector<OldPad>& newPads)
	{
		for (OldPad& pad : newPads)
			if (pad.status == "Charging")
				pad.battery = -1;
		if (oldPads.size() != newPads.size())
			return true;
		for (size_t i = 0; i < oldPads.size(); ++i)
		{
			const OldPad& a = oldPads[i];
			const OldPad& b = newPads[i];
			if (a.id != b.id || a.name != b.name || a.device != b.device || a.status != b.status || a.path != b.path || a.battery != b.battery)
				return true;
		}
		return false;
	}

	void testNetworkPads()
	{
		const std::vector<std::string> statuses = { "Charging", "Discharging", "Full", "", "En charge" };
		for (int iteration = 0; iteration < 4000; ++iteration)
		{
			auto makePads = [&]()
			{
				std::vector<OldPad> pads;
				for (size_t count = below(5); count > 0; --count)
				{
					OldPad pad;
					pad.id = static_cast<int32_t>(below(4));
					pad.name = randomText(4);
					pad.device = randomText(4);
					pad.status = pick(statuses);
					pad.path = randomText(5);
					pad.battery = static_cast<int32_t>(below(201)) - 100;
					pads.push_back(std::move(pad));
				}
				return pads;
			};
			const std::vector<OldPad> oldPads = makePads();
			std::vector<OldPad> newPads = below(3) == 0 ? oldPads : makePads();
			if (below(2) == 0 && !newPads.empty())
				newPads[below(newPads.size())].status = "Charging";
			std::vector<OldPad> modelNew = newPads;
			const bool expected = oldPadsChanged(oldPads, modelNew);

			auto toViews = [](const std::vector<OldPad>& pads)
			{
				std::vector<EsNetworkPad> views;
				views.reserve(pads.size());
				for (const OldPad& pad : pads)
					views.push_back({ pad.id, view(pad.name), view(pad.device), view(pad.status), view(pad.path), pad.battery });
				return views;
			};
			std::vector<EsNetworkPad> oldViews = toViews(oldPads);
			std::vector<EsNetworkPad> newViews = toViews(newPads);
			const bool got = es_network_pads_update(oldViews.data(), oldViews.size(), newViews.data(), newViews.size());
			check(got == expected, "pads changed " + std::to_string(iteration));
			for (size_t i = 0; i < newViews.size() && i < modelNew.size(); ++i)
			{
				check(newViews[i].battery == modelNew[i].battery, "pad battery normalized " + std::to_string(iteration));
				check(text(newViews[i].name) == modelNew[i].name && text(newViews[i].status) == modelNew[i].status, "pad fields kept");
			}
		}

		// A charging pad has no battery value, directly and through a reading.
		EsNetworkPad pad = { 1, view(std::string("Pad")), view(std::string("dev")), view(std::string("Charging")), view(std::string("/dev/input/event0")), 80 };
		check(es_network_pad_battery(pad.status, pad.battery) == -1, "charging battery");
		check(es_network_pads_update(nullptr, 0, &pad, 1), "first reading changed");
		check(pad.battery == -1, "first reading battery normalized");
	}

	// ================= Launch selection =================

	struct OldSelectionInput
	{
		std::string gameEmulator, gameCore;
		std::optional<std::string> challengeCore;
		std::optional<std::pair<bool, std::string>> versus;
		bool savePresent = false;
		bool saveValid = false;
		std::string saveEmulator, saveCore;
		bool saveActive = false;
		int netplayMode = 0;
		std::string requestedCore;
		std::vector<std::pair<std::string, std::string>> cores;
	};

	struct OldSelectionResult
	{
		std::string emulator, core;
		int activeCalls = 0;
		int coreCalls = 0;
	};

	OldSelectionResult oldSelectEmulator(const OldSelectionInput& input)
	{
		OldSelectionResult result;
		result.emulator = input.gameEmulator;
		result.core = input.gameCore;
		if (input.challengeCore)
		{
			result.emulator = "libretro";
			result.core = *input.challengeCore;
		}
		else if (input.versus)
		{
			result.emulator = input.versus->first ? "flycast" : "libretro";
			result.core = input.versus->second;
		}

		if (input.savePresent && input.saveValid && !input.saveEmulator.empty())
		{
			result.activeCalls++;
			if (!input.saveActive)
			{
				result.emulator = input.saveEmulator;
				result.core = input.saveCore;
			}
		}

		if (input.netplayMode == 1 && !input.requestedCore.empty() && input.requestedCore != result.core)
		{
			result.coreCalls++;
			for (const auto& [emulator, core] : input.cores)
				if (core == input.requestedCore)
				{
					result.emulator = emulator;
					result.core = core;
					break;
				}
		}
		return result;
	}

	struct ActiveSelectionContext
	{
		bool active = false;
		int calls = 0;
	};

	bool selectionIsActive(void* context)
	{
		ActiveSelectionContext* state = static_cast<ActiveSelectionContext*>(context);
		state->calls++;
		return state->active;
	}

	struct CoreSelectionContext
	{
		const std::vector<std::pair<std::string, std::string>>* cores = nullptr;
		int calls = 0;
	};

	void selectionEachCore(void* context, void* out, EsGameCorePairAdd add)
	{
		CoreSelectionContext* state = static_cast<CoreSelectionContext*>(context);
		state->calls++;
		for (const auto& [emulator, core] : *state->cores)
			add(out, view(emulator), view(core));
	}

	void testLaunchSelection()
	{
		const std::vector<std::string> names = { "", "mame", "libretro", "fbneo", "duckstation", "flycast" };
		for (int iteration = 0; iteration < 8000; ++iteration)
		{
			OldSelectionInput input;
			input.gameEmulator = pick(names);
			input.gameCore = pick(names);
			if (below(3) == 0)
				input.challengeCore = pick(names);
			if (below(3) == 0)
				input.versus = { below(2) == 0, pick(names) };
			input.savePresent = below(3) != 0;
			input.saveValid = below(3) != 0;
			input.saveEmulator = pick(names);
			input.saveCore = pick(names);
			input.saveActive = below(2) == 0;
			input.netplayMode = static_cast<int>(below(4));
			input.requestedCore = pick(names);
			for (size_t count = below(5); count > 0; --count)
				input.cores.push_back({ pick(names), pick(names) });

			const OldSelectionResult expected = oldSelectEmulator(input);
			ActiveSelectionContext activeContext{ input.saveActive };
			CoreSelectionContext coreContext{ &input.cores };
			const EsGameSaveStateInput save = { input.savePresent, input.saveValid, view(input.saveEmulator), view(input.saveCore), &activeContext, selectionIsActive };
			const EsGameNetplayInput netplay = { input.netplayMode == 1, view(input.requestedCore), &coreContext, selectionEachCore };
			const std::string empty;
			const std::string challenge = input.challengeCore ? *input.challengeCore : empty;
			const std::string versusCore = input.versus ? input.versus->second : empty;
			const bool versus = input.versus.has_value();
			const bool flycast = input.versus && input.versus->first;
			const EsSelectedEmulator got = es_game_select_emulator(view(input.gameEmulator), view(input.gameCore),
			    input.challengeCore.has_value(), view(challenge), versus, flycast, view(versusCore), &save, &netplay);
			check(text(got.emulator) == expected.emulator && text(got.core) == expected.core,
			    "select emulator " + std::to_string(iteration) + " got " + text(got.emulator) + "/" + text(got.core) + " expected " + expected.emulator + "/" + expected.core);
			check(activeContext.calls == expected.activeCalls, "active calls " + std::to_string(iteration));
			check(coreContext.calls == expected.coreCalls, "core calls " + std::to_string(iteration));
		}
	}
}   // namespace

int main()
{
	testCustomFeatures();
	testFilters();
	testMetadata();
	testRandomPlaylist();
	testLanguage();
	testEmulatorRules();
	testContentFiles();
	testNetworkPads();
	testLaunchSelection();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%zu failures\n", failures);
	return failures == 0 ? 0 : 1;
}
