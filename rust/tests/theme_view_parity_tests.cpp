// Compares the rules of the views and elements of the themes in Rust with the C++ code they
// replaced: ThemeDataView.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_theme_view.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270101);   // always the same data, so a failure can be reproduced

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

	std::string randomBytes(int maxLength)
	{
		static const unsigned char BYTES[] = { 0, 1, ' ', '-', '.', '/', 'A', 'a', 'e', 'g', 'i', 'm', 't', 'x', '\n', 0x80, 0xFF };
		const int length = below(maxLength + 1);
		std::string value;
		for (int i = 0; i < length; ++i)
			value.push_back(static_cast<char>(BYTES[below(static_cast<int>(sizeof(BYTES)))]));
		return value;
	}

	// What the old ThemeDataView.cpp read from ThemeData::ThemeView.
	struct OldElement
	{
		std::string type;
		int extra = 0;
		std::set<std::string> storyboards;
	};

	struct OldView
	{
		std::string baseType;
		std::string displayName;
		bool isCustomView = false;
		std::map<std::string, OldElement> elements;
	};

	struct OldTheme
	{
		std::map<std::string, OldView> views;

		const OldView* getView(const std::string& view) const
		{
			auto it = views.find(view);
			return it == views.cend() ? nullptr : &it->second;
		}
	};

	// A translation that behaves like `_`: it reads a C string, stopping at the first zero byte.
	struct Translator
	{
		std::map<std::string, std::string> words;
		int calls = 0;
	};

	std::string translated(Translator& translator, const std::string& value)
	{
		++translator.calls;
		const std::string key(value.c_str());
		auto found = translator.words.find(key);
		return found == translator.words.end() ? key : found->second;
	}

	void translateCallback(void* context, EsText view, void* out, EsAppend add)
	{
		auto* translator = static_cast<Translator*>(context);
		const std::string result = translated(*translator, text(view));
		add(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	// ThemeData::getCustomViewBaseType, copied from ThemeDataView.cpp before the port.
	std::string oldGetCustomViewBaseType(const OldTheme& theme, const std::string& view)
	{
		const OldView* themeView = theme.getView(view);
		if (themeView != nullptr)
			return themeView->baseType;

		return "";
	}

	// ThemeData::getViewDisplayName, copied from ThemeDataView.cpp before the port.
	std::string oldGetViewDisplayName(const OldTheme& theme, const std::string& view, Translator& translator)
	{
		const OldView* themeView = theme.getView(view);
		if (themeView != nullptr)
		{
			if (themeView->displayName.empty())
				return translated(translator, view);

			return themeView->displayName;
		}

		return view;
	}

	// ThemeData::isCustomView, copied from ThemeDataView.cpp before the port.
	bool oldIsCustomView(const OldTheme& theme, const std::string& view)
	{
		const OldView* themeView = theme.getView(view);
		if (themeView != nullptr)
			return themeView->isCustomView;

		return false;
	}

	// ThemeData::getElement, copied from ThemeDataView.cpp before the port.
	const OldElement* oldGetElement(const OldTheme& theme, const std::string& view, const std::string& element, const std::string& expectedType, std::string& warning)
	{
		const OldView* themeView = theme.getView(view);
		if (themeView == nullptr)
			return nullptr;   // not found

		auto elemIt = themeView->elements.find(element);
		if (elemIt == themeView->elements.cend())
			return nullptr;

		if (elemIt->second.type != expectedType && !expectedType.empty())
		{
			warning = " requested mismatched theme type for [" + view + "." + element + "] - expected \"" + expectedType + "\", got \"" + elemIt->second.type + "\"";
			return nullptr;
		}

		return &elemIt->second;
	}

	// ThemeData::getElementNames, copied from ThemeDataView.cpp before the port.
	std::vector<std::string> oldGetElementNames(const OldTheme& theme, const std::string& view, const std::string& expectedType)
	{
		std::vector<std::string> ret;

		const OldView* themeView = theme.getView(view);
		if (themeView != nullptr)
		{
			for (auto& element : themeView->elements)
				if (element.second.type == expectedType)
					ret.push_back(element.first);
		}

		return ret;
	}

	enum class Kind
	{
		Unknown,
		Component,
		Image,
		Text,
		NinePatch,
		Video,
		ScreenShader,
		StackPanel,
		Clock,
		NetworkIcon,
		BatteryIcon,
		BatteryText,
		WebImage,
		Rating,
		Rectangle,
	};

	// ThemeData::createExtraComponent, the choice of class copied from ThemeDataView.cpp before the port.
	Kind oldComponentKind(const std::string& type)
	{
		if (type == "container" || type == "control")
			return Kind::Component;
		if (type == "image")
			return Kind::Image;
		if (type == "text")
			return Kind::Text;
		if (type == "ninepatch")
			return Kind::NinePatch;
		if (type == "video")
			return Kind::Video;
		if (type == "screenshader")
			return Kind::ScreenShader;
		if (type == "stackpanel")
			return Kind::StackPanel;
		if (type == "clock")
			return Kind::Clock;
		if (type == "networkIcon")
			return Kind::NetworkIcon;
		if (type == "batteryIcon")
			return Kind::BatteryIcon;
		if (type == "batteryText")
			return Kind::BatteryText;
		if (type == "webimage")
			return Kind::WebImage;
		if (type == "rating")
			return Kind::Rating;
		if (type == "rectangle")
			return Kind::Rectangle;
		return Kind::Unknown;
	}

	Kind kindOf(EsThemeComponentKind kind)
	{
		switch (kind)
		{
		case EsThemeComponentKind::Unknown:
			return Kind::Unknown;
		case EsThemeComponentKind::Component:
			return Kind::Component;
		case EsThemeComponentKind::Image:
			return Kind::Image;
		case EsThemeComponentKind::Text:
			return Kind::Text;
		case EsThemeComponentKind::NinePatch:
			return Kind::NinePatch;
		case EsThemeComponentKind::Video:
			return Kind::Video;
		case EsThemeComponentKind::ScreenShader:
			return Kind::ScreenShader;
		case EsThemeComponentKind::StackPanel:
			return Kind::StackPanel;
		case EsThemeComponentKind::Clock:
			return Kind::Clock;
		case EsThemeComponentKind::NetworkIcon:
			return Kind::NetworkIcon;
		case EsThemeComponentKind::BatteryIcon:
			return Kind::BatteryIcon;
		case EsThemeComponentKind::BatteryText:
			return Kind::BatteryText;
		case EsThemeComponentKind::WebImage:
			return Kind::WebImage;
		case EsThemeComponentKind::Rating:
			return Kind::Rating;
		case EsThemeComponentKind::Rectangle:
			return Kind::Rectangle;
		}
		return Kind::Unknown;
	}

	const unsigned int WITH_ACTIVATESTORYBOARD = 1;
	const unsigned int WITHOUT_ACTIVATESTORYBOARD = 2;
	const unsigned int PERGAMEEXTRAS = 4;
	const unsigned int ALL_EXTRAS = 1 + 2 + 4;

	struct Storyboards
	{
		std::set<std::string> present;
		mutable std::vector<std::string> asked;

		bool has(const std::string& event) const
		{
			asked.push_back(event);
			return present.count(event) != 0;
		}
	};

	// ThemeData::makeExtras, the condition that imports an extra element, copied from
	// ThemeDataView.cpp before the port.
	bool oldTakeExtra(const OldElement& elem, unsigned int type, const Storyboards& storyboards)
	{
		if (elem.extra)
		{
			if (type != ALL_EXTRAS)
			{
				bool take = false;

				const bool hasActivationStoryBoard = storyboards.has("activate") || storyboards.has("activateNext") || storyboards.has("activatePrev");

				if ((type & WITH_ACTIVATESTORYBOARD) == WITH_ACTIVATESTORYBOARD && hasActivationStoryBoard)
					take = true;

				if ((type & WITHOUT_ACTIVATESTORYBOARD) == WITHOUT_ACTIVATESTORYBOARD && !hasActivationStoryBoard)
					take = true;

				if ((type & PERGAMEEXTRAS) == PERGAMEEXTRAS && elem.extra == 3)
					take = true;

				if (!take)
					return false;
			}

			return true;
		}

		return false;
	}

	bool hasStoryboardCallback(const void* element, EsText event)
	{
		return static_cast<const Storyboards*>(element)->has(text(event));
	}

	std::string newBaseType(bool exists, const std::string& baseType)
	{
		std::string got;
		es_theme_view_base_type(exists, asText(baseType), &got, append);
		return got;
	}

	std::string newDisplayName(bool exists, const std::string& view, const std::string& displayName, Translator& translator)
	{
		std::string got;
		es_theme_view_display_name(exists, asText(view), asText(displayName), &translator, translateCallback, &got, append);
		return got;
	}

	void checkView(const OldTheme& theme, const std::string& view, const Translator& words)
	{
		const OldView* oldView = theme.getView(view);
		const bool exists = oldView != nullptr;
		const std::string baseType = exists ? oldView->baseType : "ignored";
		const std::string displayName = exists ? oldView->displayName : "";

		const std::string expectedBase = oldGetCustomViewBaseType(theme, view);
		const std::string gotBase = newBaseType(exists, baseType);
		check(gotBase == expectedBase, "base type of " + view);

		Translator expectedTranslator = words;
		const std::string expectedDisplay = oldGetViewDisplayName(theme, view, expectedTranslator);
		Translator gotTranslator = words;
		const std::string gotDisplay = newDisplayName(exists, view, displayName, gotTranslator);
		check(gotDisplay == expectedDisplay, "display name of " + view);
		check(gotTranslator.calls == expectedTranslator.calls, "translations of " + view);

		const bool expectedCustom = oldIsCustomView(theme, view);
		const bool gotCustom = es_theme_view_is_custom(exists, exists && oldView->isCustomView);
		check(gotCustom == expectedCustom, "custom view " + view);
	}

	void checkElement(const OldTheme& theme, const std::string& view, const std::string& element, const std::string& expectedType)
	{
		std::string expectedWarning;
		const OldElement* expected = oldGetElement(theme, view, element, expectedType, expectedWarning);

		const OldView* oldView = theme.getView(view);
		const OldElement* found = nullptr;
		if (oldView != nullptr)
		{
			auto it = oldView->elements.find(element);
			if (it != oldView->elements.cend())
				found = &it->second;
		}

		const EsText actualType = found != nullptr ? asText(found->type) : EsText{};
		const EsThemeElementOutcome outcome = es_theme_element_lookup(found != nullptr, actualType, asText(expectedType));
		std::string gotWarning;
		if (outcome == EsThemeElementOutcome::Mismatch)
			gotWarning = " requested mismatched theme type for [" + view + "." + element + "] - expected \"" + expectedType + "\", got \"" + (found != nullptr ? found->type : "") + "\"";

		const EsThemeElementOutcome expectedOutcome = expected != nullptr ? EsThemeElementOutcome::Match : expectedWarning.empty() ? EsThemeElementOutcome::NotFound
		                                                                                                                           : EsThemeElementOutcome::Mismatch;
		check(outcome == expectedOutcome, "element lookup of " + view + "." + element);
		check(gotWarning == expectedWarning, "element warning of " + view + "." + element);
	}

	std::vector<std::string> newElementNames(const OldTheme& theme, const std::string& view, const std::string& expectedType)
	{
		std::vector<std::string> ret;
		const OldView* oldView = theme.getView(view);
		if (oldView != nullptr)
		{
			for (auto& element : oldView->elements)
				if (es_theme_type_matches(asText(element.second.type), asText(expectedType)))
					ret.push_back(element.first);
		}
		return ret;
	}

	void checkExtra(const OldElement& elem, unsigned int type)
	{
		Storyboards storyboards;
		storyboards.present = elem.storyboards;

		const bool expected = oldTakeExtra(elem, type, storyboards);
		const std::vector<std::string> expectedAsked = storyboards.asked;

		storyboards.asked.clear();
		const bool got = es_theme_extra_included(elem.extra, type, &storyboards, hasStoryboardCallback);
		check(got == expected, "extra import of " + std::to_string(elem.extra) + " with type " + std::to_string(type));
		check(storyboards.asked == expectedAsked, "storyboard queries for " + std::to_string(elem.extra) + " with type " + std::to_string(type));
	}

	Translator sampleWords()
	{
		Translator translator;
		translator.words = {
			{ "basic", "base_fr" },
			{ "grid", "grille" },
			{ "with space", "avec espace" },
			{ "with", "avec" },
			{ "odd", "impair" },
			{ std::string("\xff\xfe\x80", 3), "octets" },
			{ "empty", "" },
		};
		return translator;
	}

	OldTheme sampleTheme()
	{
		OldTheme theme;

		OldView basic;
		basic.baseType = "basic";
		basic.displayName = "Basic view";
		basic.isCustomView = false;
		basic.elements["logo"] = { "image", 1, { "activate" } };
		basic.elements["label"] = { "text", 0, {} };
		basic.elements["emptyType"] = { "", 0, {} };
		basic.elements[std::string("odd\0name", 8)] = { std::string("a\0b", 3), 0, {} };
		theme.views["basic"] = basic;

		OldView custom;
		custom.baseType = "detailed";
		custom.displayName = "";
		custom.isCustomView = true;
		custom.elements["panel"] = { "ninepatch", 3, { "activateNext" } };
		custom.elements["box"] = { "container", 2, {} };
		custom.elements["ctrl"] = { "control", 3, { "activatePrev" } };
		theme.views["custom"] = custom;

		OldView unnamed;
		unnamed.baseType = "";
		unnamed.displayName = "";
		unnamed.isCustomView = false;
		unnamed.elements["show"] = { "video", 1, { "activate", "activateNext" } };
		theme.views["unnamed"] = unnamed;

		OldView oddName;
		oddName.baseType = std::string("grid\0base", 9);
		oddName.displayName = std::string("shown\0name", 10);
		oddName.isCustomView = true;
		oddName.elements[std::string("key\0part", 8)] = { "screenshader", 0, {} };
		theme.views[std::string("odd\0name", 8)] = oddName;

		OldView oddBytes;
		oddBytes.baseType = std::string("\xff\xfe\x80", 3);
		oddBytes.displayName = "";
		oddBytes.isCustomView = true;
		theme.views[std::string("\xff\xfe\x80", 3)] = oddBytes;

		return theme;
	}

	void testViews()
	{
		const OldTheme theme = sampleTheme();
		Translator words = sampleWords();

		for (const std::string& view : { std::string("basic"), std::string("custom"), std::string("unnamed"), std::string("odd\0name", 8), std::string("\xff\xfe\x80", 3), std::string("missing"), std::string("with space"), std::string("empty"), std::string(""), std::string("\0", 1) })
			checkView(theme, view, words);

		check(newBaseType(false, "basic") == "", "a missing view has no base type");
		check(newBaseType(true, std::string("odd\0base", 8)) == std::string("odd\0base", 8), "a base type keeps its bytes");
		check(newDisplayName(false, "basic", "ignored", words) == "basic", "a missing view ignores its display name");
		check(!es_theme_view_is_custom(false, true), "a missing view is not custom");
	}

	void testElements()
	{
		const OldTheme theme = sampleTheme();
		const std::vector<std::string> expectedTypes = { "", "image", "text", std::string("a\0b", 3), "container", "control", "missing", "Image" };
		const std::vector<std::string> views = { "basic", "custom", "unnamed", "odd", std::string("odd\0name", 8), std::string("missing"), "" };

		for (const std::string& view : views)
		{
			const OldView* oldView = theme.getView(view);
			for (const std::string& expectedType : expectedTypes)
			{
				if (oldView != nullptr)
				{
					for (const auto& element : oldView->elements)
						checkElement(theme, view, element.first, expectedType);
				}
				checkElement(theme, view, "missing", expectedType);
				checkElement(theme, view, "", expectedType);

				const std::vector<std::string> expectedNames = oldGetElementNames(theme, view, expectedType);
				const std::vector<std::string> gotNames = newElementNames(theme, view, expectedType);
				check(gotNames == expectedNames, "element names of " + view + " with type " + expectedType);
			}
		}

		check(es_theme_element_lookup(false, asText("text"), asText("image")) == EsThemeElementOutcome::NotFound, "a missing element is not found");
		check(es_theme_element_lookup(true, asText(""), asText("")) == EsThemeElementOutcome::Match, "an empty type matches an empty expectation");
		check(es_theme_element_lookup(true, asText("text"), asText("")) == EsThemeElementOutcome::Match, "an empty expectation matches any type");
		check(es_theme_type_matches(asText(""), asText("")), "the empty type matches itself");
		check(!es_theme_type_matches(asText(""), asText("text")), "the empty type is not text");
	}

	void testComponentKinds()
	{
		const std::vector<std::string> types = {
			"container", "control", "image", "text", "ninepatch", "video", "screenshader",
			"stackpanel", "clock", "networkIcon", "batteryIcon", "batteryText", "webimage",
			"rating", "rectangle", "", "Text", "IMAGE", "container ", "batteryicon", "unknown",
			std::string("text\0", 5), std::string("\xff", 1), "screenShader"
		};

		for (const std::string& type : types)
		{
			const Kind expected = oldComponentKind(type);
			const Kind got = kindOf(es_theme_component_kind(asText(type)));
			check(got == expected, "component kind of " + type);
		}

		for (int i = 0; i < 200; ++i)
		{
			const std::string type = randomBytes(16);
			check(kindOf(es_theme_component_kind(asText(type))) == oldComponentKind(type), "random component kind");
		}
	}

	void testExtras()
	{
		static const char* const EVENTS[] = { "activate", "activateNext", "activatePrev" };
		const int extras[] = { 0, 1, 2, 3, 4, 99, -1 };

		for (int extra : extras)
		{
			for (unsigned int type = 0; type < 16; ++type)
			{
				for (int mask = 0; mask < 8; ++mask)
				{
					OldElement elem;
					elem.extra = extra;
					for (int event = 0; event < 3; ++event)
						if (mask & (1 << event))
							elem.storyboards.insert(EVENTS[event]);
					if (mask == 7)
						elem.storyboards.insert("select");   // an unrelated storyboard changes nothing
					checkExtra(elem, type);
				}
			}
		}

		for (int i = 0; i < 1000; ++i)
		{
			OldElement elem;
			elem.extra = static_cast<int>(generator());
			const unsigned int type = generator();
			for (const char* event : EVENTS)
				if (below(2) == 0)
					elem.storyboards.insert(event);
			checkExtra(elem, type);
		}
	}

	void testRandom()
	{
		const Translator words = sampleWords();
		for (int round = 0; round < 250; ++round)
		{
			OldTheme theme;
			const int viewCount = 1 + below(5);
			for (int i = 0; i < viewCount; ++i)
			{
				OldView view;
				view.baseType = below(3) == 0 ? "basic" : randomBytes(10);
				view.displayName = below(3) == 0 ? "" : randomBytes(10);
				view.isCustomView = below(2) == 0;
				const int elementCount = below(6);
				for (int j = 0; j < elementCount; ++j)
				{
					OldElement element;
					element.type = below(2) == 0 ? randomBytes(8) : (below(2) == 0 ? std::string("text") : std::string("a\0b", 3));
					element.extra = below(2) == 0 ? 0 : below(5) - 1;
					view.elements[randomBytes(6)] = element;
				}
				theme.views[randomBytes(8)] = view;
			}

			for (int i = 0; i < 15; ++i)
			{
				const std::string viewName = below(2) == 0 ? randomBytes(8) : below(2) == 0 ? "text"
				                                                                            : std::string("a\0b", 3);
				checkView(theme, viewName, words);

				const OldView* oldView = theme.getView(viewName);
				const std::string element = below(2) == 0 ? randomBytes(8) : std::string("key", 3);
				const std::string expectedType = below(3) == 0 ? "" : below(2) == 0 ? randomBytes(8)
				                                                                    : "text";
				checkElement(theme, viewName, element, expectedType);
				check(newElementNames(theme, viewName, expectedType) == oldGetElementNames(theme, viewName, expectedType), "random element names");

				if (oldView != nullptr)
				{
					OldElement elem;
					elem.extra = below(5) - 1;
					for (const char* event : { "activate", "activateNext", "activatePrev" })
						if (below(2) == 0)
							elem.storyboards.insert(event);
					checkExtra(elem, generator() % 16);
				}
			}
		}
	}
}   // namespace

int main()
{
	testViews();
	testElements();
	testComponentKinds();
	testExtras();
	testRandom();

	if (failures == 0)
		std::printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
