// Compares the themes read in Rust, through ThemeData, with the C++ code they replaced (reference/): each view,
// element, property, variable and choice, what the storyboards do, and the log. Built with -DES_TESTS=ON, run with ctest.
//
// The themes are made up. With the files of real themes as arguments, it reads them for many systems and settings.

#include "reference/OldThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "ThemeFileCache.h"
#include "StoryPlay.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <string>
#include <unistd.h>
#include <vector>

// What the themes need from the rest of ES
namespace
{
	std::map<std::string, std::string> settings;
	std::string locale;
	std::string architecture;
	bool isSmall = false;
	bool isVertical = false;
	bool isReal = false;   // the themes are not made up
	std::set<std::string> logged;
	std::ostringstream logStream;
}   // namespace

bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = false;
Settings::Settings() {}

Settings* Settings::getInstance()
{
	static Settings instance;
	return &instance;
}

std::string Settings::getString(const std::string& name)
{
	const auto it = settings.find(name);
	return it != settings.cend() ? it->second : "";
}

bool Settings::getBool(const std::string& name)
{
	return getString(name) == "yes";
}

int Settings::getInt(const std::string& name)
{
	return static_cast<int>(name.size());
}

float Settings::getFloat(const std::string& name)
{
	return static_cast<float>(name.size()) / 3.0f;
}

SettingType Settings::getSettingType(const std::string& name)
{
	if (name.starts_with("Show"))
		return SettingType::Bool;
	if (name.starts_with("Int"))
		return SettingType::Int;
	return name.starts_with("Float") ? SettingType::Float : SettingType::String;
}

std::vector<std::string> Settings::getSettingsNames()
{
	std::vector<std::string> names{ "IntSize", "FloatSize" };
	for (const auto& [name, value] : settings)
		names.push_back(name);
	return names;
}

SystemConf::SystemConf() {}

SystemConf* SystemConf::getInstance()
{
	static SystemConf instance;
	return &instance;
}

std::string SystemConf::get(const std::string&)
{
	return locale;
}

const std::string& EsLocale::language()
{
	return locale;
}

ResourceManager::ResourceManager() {}

ResourceManager::~ResourceManager() {}

std::shared_ptr<ResourceManager>& ResourceManager::getInstance()
{
	static std::shared_ptr<ResourceManager> instance(new ResourceManager());
	return instance;
}

bool ResourceManager::fileExists(const std::string& path) const
{
	std::error_code error;
	if (std::filesystem::exists(path, error))
		return true;
	return !isReal && path.ends_with(".png") && path.size() % 3 != 0;
}

Paths* Paths::_instance = nullptr;
Paths::Paths() : mUserThemesPath("/home/me/themes") {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

std::string Utils::Platform::getArchString()
{
	return architecture;
}

bool Renderer::isSmallScreen()
{
	return isSmall;
}

int Renderer::getScreenWidth()
{
	return 1000;
}

int Renderer::getScreenHeight()
{
	return isVertical ? 1500 : 500;
}

LogLevel Log::mReportingLevel = LogDebug;
bool Log::mEnabled = true;
Log::Log(LogLevel level) : mLevel(level) {}

Log::~Log()
{
	// some lines were written twice
	logged.insert(std::to_string(mLevel) + logStream.str());
	logStream.str("");
}

std::ostringstream& Log::stream()
{
	return logStream;
}

namespace
{
	using Property = ThemeElement::Property;

	int failures = 0;
	size_t themes = 0;
	size_t elements = 0;
	size_t properties = 0;
	size_t animations = 0;
	size_t errors = 0;

	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	bool chance(unsigned int percent)
	{
		return generator() % 100 < percent;
	}

	std::string number(double value)
	{
		char text[64];
		std::snprintf(text, sizeof(text), "%a", value);
		return text;
	}

	std::string describe(const Property& property)
	{
		switch (property.type)
		{
		case Property::String:
			return "text " + property.s;
		case Property::Int:
			return "int " + std::to_string(property.i);
		case Property::Float:
			return "float " + number(property.f);
		case Property::Bool:
			return property.b ? "true" : "false";
		case Property::Pair:
			return "pair " + number(property.v.x()) + " " + number(property.v.y());
		case Property::Rect:
			return "rect " + number(property.r.x()) + " " + number(property.r.y()) + " " + number(property.r.z()) + " " + number(property.r.w()) + ", " + number(property.v.x()) + " " + number(property.v.y());
		case Property::Unknown:
			break;
		}
		return "none";
	}

	std::set<std::string> events;   // of all the storyboards that the C++ code has read

	// What a component receives from the storyboard, when `{game:kid}` and the others are false, then true
	template <typename Play>
	std::string describeStoryboard(const std::string& event, const Play& play)
	{
		std::string out = "  @" + event + ":\n";
		for (bool isTrue : { false, true })
			out += "    " + play(static_cast<unsigned int>(event.size()) + (isTrue ? 100 : 0), StoryPlay::makeBinder(isTrue)) + "\n";
		return out;
	}

	std::string describeStoryboards(const OldThemeElement& element)
	{
		std::string out;
		for (const auto& [event, storyboard] : element.mStoryBoards)
		{
			events.insert(event);
			animations += storyboard->animations.size();
			ThemeStoryboard copy(*storyboard);
			out += describeStoryboard(event, [&copy](unsigned int seed, const EsBinder& binder)
			    {
				for (ThemeAnimation* animation : copy.animations)
					if (!animation->enabledExpression.empty())
						animation->enabled = es_binding_is_enabled(&binder, StoryPlay::view(animation->enabledExpression));
				StoryPlay::Component component;
				StoryPlay::OldPlayer player(copy, component);
				return StoryPlay::play(player, component, seed); });
		}
		return out;
	}

	std::string describeStoryboards(const ThemeElement& element)
	{
		std::string out;
		const Storyboards copy = copyStoryboards(element.storyboards);
		for (const std::string& event : events)
			if (es_storyboards_have(copy.get(), StoryPlay::view(event), {}))
				out += describeStoryboard(event, [&copy, &event](unsigned int seed, const EsBinder& binder)
				    {
					es_storyboards_bind(copy.get(), &binder);
					StoryPlay::Component component;
					StoryPlay::NewPlayer player(copy.get(), event, component);
					return StoryPlay::play(player, component, seed); });
		return out;
	}

	template <typename Element>
	void describe(const std::string& name, const Element& element, const std::string& indentation, std::string& out)
	{
		++elements;
		out += indentation + name + " (" + element.type + ", " + std::to_string(element.extra) + ")\n";
		std::map<std::string, Property> sorted(element.properties.cbegin(), element.properties.cend());
		properties += sorted.size();
		for (const auto& [key, property] : sorted)
			out += indentation + "  " + key + " = " + describe(property) + "\n";
		out += describeStoryboards(element);
		for (const auto& [key, child] : element.children)
			describe(key, child, indentation + "    ", out);
	}

	template <typename View>
	void describeView(const std::string& name, const View& view, std::string& out)
	{
		out += "# " + name + " (" + view.displayName + ") from " + view.baseType + (view.isCustomView ? ", custom" : "") + ", " + view.extraTransition + "/" + view.extraTransitionDirection + "/" + number(view.extraTransitionSpeed) + "\n order";
		for (const auto& key : view.orderedKeys)
			out += " " + key;
		out += "\n";
		for (const auto& [key, element] : view.elements)
			describe(key, element, " ", out);
	}

	std::string describeSubsets(const std::vector<Subset>& subsets)
	{
		std::string out;
		for (const auto& subset : subsets)
		{
			out += "% " + subset.subset + "/" + subset.name + "/" + subset.displayName + "/" + subset.subSetDisplayName;
			for (const auto& view : subset.appliesTo)
				out += "/" + view;
			out += "\n";
		}
		return out;
	}

	const std::vector<std::string> SPECIAL_VIEWS{ "menu", "system", "screen", "splash" };

	std::string describe(OldThemeData& theme, const std::vector<std::string>& variables)
	{
		std::string out = theme.mSystemThemeFolder + ", " + theme.mDefaultView + ", " + theme.mDefaultTransition + "\n" + describeSubsets(theme.mSubsets);
		for (const auto& [name, view] : theme.mViews)
			if (std::ranges::find(SPECIAL_VIEWS, name) == SPECIAL_VIEWS.cend())
				describeView(name, view, out);
		for (const auto& name : SPECIAL_VIEWS)
			if (theme.mViews.find(name) != theme.mViews.end())
				describeView(name, theme.mViews.find(name)->second, out);
		for (const auto& name : variables)
			out += name + ": " + theme.getVariable(name) + "\n";
		return out;
	}

	std::string describe(ThemeData& theme, const std::vector<std::string>& variables)
	{
		std::string out = theme.getSystemThemeFolder() + ", " + theme.getDefaultView() + ", " + theme.getDefaultTransition() + "\n" + describeSubsets(theme.getSubSets());
		for (const auto& name : theme.getViewsOfTheme())
			describeView(name.first, *theme.getView(name.first), out);
		for (const auto& name : SPECIAL_VIEWS)
			if (theme.hasView(name))
				describeView(name, *theme.getView(name), out);
		for (const auto& name : variables)
			out += name + ": " + theme.getVariable(name) + "\n";
		return out;
	}

	std::string takeLog()
	{
		std::string out;
		for (const auto& line : logged)
			out += "! " + line + "\n";
		logged.clear();
		return out;
	}

	// The first line that is not the same
	void compare(const std::string& result, const std::string& expected, const std::string& what)
	{
		if (result == expected || ++failures > 15)
			return;
		const size_t at = std::mismatch(result.cbegin(), result.cend(), expected.cbegin(), expected.cend()).first - result.cbegin();
		const auto line = [at](const std::string& text)
		{
			const size_t start = at == 0 ? 0 : text.rfind('\n', at - 1) + 1;
			const size_t from = std::max(start, at > 100 ? at - 100 : 0);
			return text.substr(from, std::min<size_t>(text.find('\n', at) - from, 300));
		};
		std::fprintf(stderr, "%s:\n  Rust: %s\n  C++:  %s\n", what.c_str(), line(result).c_str(), line(expected).c_str());
	}

	struct Load
	{
		std::string file;   // or the XML
		std::string system;
		std::map<std::string, std::string> variables;
		std::string gameFile;
		std::string gameView;
		bool isFile = true;
	};

	double oldTime = 0.0;
	double newTime = 0.0;

	void compareLoad(const Load& load, const std::string& what)
	{
		using Clock = std::chrono::steady_clock;
		++themes;
		const auto start = Clock::now();
		OldThemeData old;
		std::string oldError;
		try
		{
			old.loadFile(load.system, load.variables, load.file, load.isFile);
		}
		catch (const OldThemeException& e)
		{
			oldError = e.msg;
		}
		const auto middle = Clock::now();
		const std::string oldLog = takeLog();

		const auto newStart = Clock::now();
		ThemeData theme;
		std::string error;
		try
		{
			theme.loadFile(load.system, load.variables, load.file, load.isFile);
		}
		catch (const ThemeException& e)
		{
			error = e.what();
			++errors;
		}
		newTime += std::chrono::duration<double>(Clock::now() - newStart).count();
		oldTime += std::chrono::duration<double>(middle - start).count();
		compare(takeLog(), oldLog, what + ", log");
		compare(error, oldError, what + ", error");

		std::vector<std::string> variables;
		for (const auto& [name, value] : old.mVariables)
			variables.push_back(name);
		// The C++ code first: it gives the events
		const std::string expected = describe(old, variables);
		compare(describe(theme, variables), expected, what);

		if (load.gameFile.empty() || !error.empty())
			return;
		auto oldCopy = old.clone(load.gameView);
		auto copy = theme.clone(load.gameView);
		const bool oldResult = oldCopy->appendFile(load.gameFile, true);
		const std::string gameLog = takeLog();
		const bool result = copy->appendFile(load.gameFile, true);
		compare(takeLog(), gameLog, what + ", log of the game");
		compare(result ? "true" : "false", oldResult ? "true" : "false", what + ", file of the game");
		const std::string expectedGame = describe(*oldCopy, variables);
		compare(describe(*copy, variables), expectedGame, what + ", game");
	}

	const std::vector<std::string> SYSTEMS{ "snes", "megadrive", "amiga", "msx", "auto-favorites", "prboom", "all", "" };

	void chooseSettings(const std::vector<std::pair<std::string, std::string>>& choices, const std::string& system)
	{
		settings = { { "ThemeSet", pick({ "my-theme", "es-theme-AlekFull-NX", "next-pixel" }) }, { "ShowHelpPrompts", pick({ "yes", "no" }) }, { "Name", "me" }, { "with.point", "1" } };
		locale = pick({ "", "fr_FR", "en_US", "pt_BR", "de" });
		architecture = pick({ "x86_64", "rpi4", "" });
		isSmall = chance(20);
		isVertical = chance(20);
		if (chance(50))
			settings["ThemeRegionName"] = pick({ "us", "eu", "jp" });
		for (const auto& [subset, name] : choices)
		{
			static const std::map<std::string, std::string> KNOWN{ { "colorset", "ThemeColorSet" }, { "iconset", "ThemeIconSet" }, { "menu", "ThemeMenu" }, { "systemview", "ThemeSystemView" }, { "gamelistview", "ThemeGamelistView" } };
			if (chance(30))
				settings[KNOWN.contains(subset) ? KNOWN.at(subset) : "subset." + subset] = name;
			else if (chance(10))
				settings["subset." + system + "." + subset] = name;
		}
	}

	std::map<std::string, std::string> systemVariables(const std::string& system)
	{
		std::map<std::string, std::string> variables{ { "global.help", "true" }, { "global.architecture", architecture }, { "screen.width", "1920.000000" }, { "screen.height", "1080" }, { "screen.ratio", "16/9" }, { "screen.vertical", "false" }, { "system.name", system }, { "system.theme", system }, { "system.fullName", "The " + system }, { "system.releaseYear", "1990" }, { "system.command", "a \"b\" ${c}" } };
		variables["system.cheevos"] = pick({ "true", "false" });
		variables["system.manufacturer"] = pick({ "Sega", "" });
		variables["system.hardwareType"] = pick({ "console", "computer", "portable" });
		return variables;
	}

	// ---- themes that are made up

	const std::vector<std::string> ELEMENTS{ "image", "text", "video", "imagegrid", "gridtile", "clock", "webimage", "batteryIcon", "networkIcon", "stackpanel", "container", "rectangle", "screenshader", "carousel", "gamecarousel", "textlist", "ninepatch", "datetime", "rating", "sound", "helpsystem", "menuIcons", "menuBackground", "menuText", "control", "batteryIndicator", "controllerActivity", "splash", "unknown" };
	const std::vector<std::string> PROPERTIES{ "pos", "size", "x", "y", "w", "h", "path", "default", "text", "color", "colorEnd", "visible", "padding", "fontPath", "fontSize", "zIndex", "value", "type", "cornerSize", "imageSource", "animate", "animateSelection", "clipRect", "iconSystem", "iconMine", "incharge", "enabled", "defaultTransition", "opacity", "logoSize", "nothing", "alignment", "format", "tile", "backgroundColor" };
	const std::vector<std::string> VALUES{ "", "1", "0.5", "0.25 0.75", "1 2 3 4", " 3  4", "-1 .5 2.x 4", "12a", "true", "false", "yes", "FF0000", "#12345678", "red", "FFF", "none", "./a.png", "./art/$system.png", "./$language/logo.png", "$country", "~/b.png", "/recalbox/share_init/system/.emulationstation/themes/a.png", ":/on.png", "{game:name}", "{game:kid}", "{random}", "{random:fanart}", "{random:other}", "${half}", "${system.name}", "${none}x", "${half", "${currentPath}/c.png", "${flag}", "${size}", "instant", "a &amp; b", "${subset.colorset}", "horizontal", "\xC3\x89t\xC3\xA9" };
	const std::vector<std::string> NAMES{ "logo", "background", "md_image", "systemcarousel", "Title", "extra1", "logo, background", "gamegrid", "text1,  image2" };
	const std::vector<std::string> VIEWS{ "system", "basic", "detailed", "grid", "video", "menu", "screen", "splash", "mine", "other", "gamecarousel" };
	const std::vector<std::pair<std::string, std::string>> CHOICES{ { "colorset", "dark" }, { "colorset", "light" }, { "iconset", "flat" }, { "iconset", "3d" }, { "menu", "one" }, { "menu", "two" }, { "systemview", "wheel" }, { "systemview", "list" }, { "gamelistview", "a" }, { "gamelistview", "b" }, { "size", "big" }, { "size", "small" }, { "Font", "Round" }, { "Font", "Square" } };

	std::string filters(unsigned int percent)
	{
		if (!chance(percent))
			return "";
		const std::string yes = pick({ "true", "false", "maybe" });
		switch (generator() % 14)
		{
		case 0:
			return " region=\"" + pick({ "us", "eu,jp", "US", "default", "" }) + "\"";
		case 1:
			return " lang=\"" + pick({ "fr", "FR_FR", "en, de", "default", "pt_BR,pt", "" }) + "\"";
		case 2:
			return " tinyScreen=\"" + yes + "\"";
		case 3:
			return " verticalScreen=\"" + yes + "\"";
		case 4:
			return " ifHelpPrompts=\"" + yes + "\"";
		case 5:
			return " ifCheevos=\"" + yes + "\"";
		case 6:
			return " ifArch=\"" + pick({ "x86_64", "RPI4|rpi5", "", " x86_64 " }) + "\"";
		case 7:
			return " ifNotArch=\"" + pick({ "x86_64", "rpi4,rpi5", "" }) + "\"";
		case 8:
		case 9:
		case 10:
		{
			const auto& choice = CHOICES[generator() % CHOICES.size()];
			return " ifSubset=\"" + choice.first + ":" + choice.second + pick({ "", "|other", ", size:big", " | flat", ":x", ",menu:one|two" }) + "\"";
		}
		default:
			return " if=\"" + pick({ "${flag}", "!${flag}", "${half} &gt; 0.4", "${system.name} == 'snes'", "lower(${system.name}) == 'snes'", "oops(", "1", "0", "", "${screen.width} &gt; 1000 &amp;&amp; ${flag}", "\"\"" }) + "\"";
		}
	}

	std::string storyboard()
	{
		std::string xml = "<storyboard event=\"" + pick({ "", "open", "${flag}", "activate" }) + "\"" + (chance(40) ? " repeat=\"" + pick({ "forever", "infinite", "none", "3", "" }) + "\"" : "") + (chance(20) ? pick({ " repeatAt=\"10\"", " repeatAt=\"-5\"", " repeatat=\"${size}\"" }) : "") + ">";
		for (size_t i = generator() % 4; i > 0; --i)
		{
			xml += "<animation property=\"" + (chance(85) ? pick(PROPERTIES) : pick({ "", "shader.speed" })) + "\"";
			if (chance(70))
				xml += " from=\"" + pick(VALUES) + "\"";
			if (chance(80))
				xml += " to=\"" + pick(VALUES) + "\"";
			xml += pick({ "", " begin=\"10\"", " duration=\"300\" begin=\"x\"" }) + pick({ "", " repeat=\"forever\"", " repeat=\"none\"", " repeat=\"2\"" }) + pick({ "", " autoReverse=\"true\"", " autoreverse=\"1\"", " autoreverse=\"yes\"" });
			xml += pick({ "", " mode=\"EaseIn\"", " easingMode=\"bump\"", " mode=\"easeInOut\"", " mode=\"easeOutQuint\"", " mode=\"what\"" }) + pick({ "", " enabled=\"true\"", " enabled=\"false\"", " enabled=\"{game:kid}\"" }) + "/>";
		}
		if (chance(30))
			xml += "<sound path=\"" + pick(VALUES) + "\"" + pick({ "", " at=\"5\"", " repeat=\"infinite\" autoreverse=\"true\"", " duration=\"7\" begin=\"2\"" }) + "/>";
		return xml + "</storyboard>";
	}

	std::string element(int depth);

	std::string content(int depth)
	{
		std::string xml;
		for (size_t i = generator() % 6; i > 0; --i)
		{
			const std::string name = pick(PROPERTIES);
			xml += "<" + name + filters(8) + ">" + pick(VALUES) + "</" + name + ">";
		}
		if (chance(20))
			xml += storyboard();
		if (depth < 3 && chance(25))
			xml += element(depth + 1);
		if (depth < 3 && chance(12))
		{
			const std::string name = pick({ "itemTemplate", "groupTemplate" });
			xml += "<" + name + ">" + content(depth + 1) + element(depth + 1) + "</" + name + ">";
		}
		if (chance(10))
			xml += pick({ "<shader>./s.png</shader>", "<shader><path>:/s.png</path><speed>${half}</speed><on>{game:kid}</on></shader>", "<menuShader>/m.png</menuShader>", "<fadeShader><path>/f.png</path></fadeShader>" });
		return xml;
	}

	std::string element(int depth)
	{
		const std::string type = pick(ELEMENTS);
		std::string xml = "<" + type + filters(10);
		if (depth == 0 ? chance(97) : chance(50))
			xml += " name=\"" + pick(NAMES) + "\"";
		if (chance(30))
			xml += " extra=\"" + pick({ "true", "static", "false", "True" }) + "\"";
		if (chance(12))
			xml += " importProperties=\"" + pick(NAMES) + "\"";
		if (chance(20))
			xml += " " + pick(PROPERTIES) + "=\"" + pick(VALUES) + "\"";
		return xml + ">" + content(depth) + "</" + type + ">";
	}

	std::string include(const std::string& file)
	{
		return "<include" + filters(10) + ">" + file + "</include>";
	}

	std::string part(int level)
	{
		const auto elementsOf = []
		{
			std::string xml;
			for (size_t i = generator() % 5; i > 0; --i)
				xml += element(0);
			return xml;
		};
		// few files include one that includes them, or it would take very long
		const std::string next = "./part" + std::to_string(level + 1) + ".xml";
		const std::string file = level < 3 ? pick({ next, next, "./$system.xml", "./${file}.xml", "./none.xml" }) : pick({ "./none.xml", chance(20) ? "part0.xml" : "./no/$system.xml" });
		const auto choice = [&]
		{
			const auto& [subset, name] = CHOICES[generator() % CHOICES.size()];
			return "<include name=\"" + name + "\"" + pick({ "", " displayName=\"The ${size}\"" });
		};

		switch (generator() % 11)
		{
		case 0:
		case 1:
			return "<variables" + filters(10) + "><flag" + filters(20) + ">" + pick({ "true", "false", "${half} == 0.5" }) + "</flag><half>" + pick({ "0.5", "${size}", "1 > 0" }) + "</half><variable name=\"size\" value=\"" + pick({ "3", "${half}", "${system.name} == 'snes'", "1 &gt; 2" }) + "\"/><file>part2</file><subset.size>Size of ${system.name}</subset.size></variables>";
		case 2:
			return include(file);
		case 3:
		{
			const auto& [subset, name] = CHOICES[generator() % CHOICES.size()];
			return "<include subset=\"" + subset + "\" name=\"" + name + "\"" + pick({ "", " displayName=\"Shown\"", " subSetDisplayName=\"${flag}\"" }) + pick({ "", " appliesTo=\"system, basic\"" }) + filters(10) + ">" + file + "</include>";
		}
		case 4:
		{
			const std::string& subset = CHOICES[generator() % CHOICES.size()].first;
			return "<subset name=\"" + subset + "\"" + pick({ "", " displayName=\"Many\"" }) + pick({ "", " appliesTo=\"grid,video\"" }) + filters(15) + ">" + choice() + filters(15) + ">" + file + "</include>" + choice() + ">" + file + "</include></subset>";
		}
		case 5:
		{
			const std::string name = pick({ "mine", "other", "mine, other", "third" });
			return "<customView name=\"" + name + "\"" + (chance(60) ? " inherits=\"" + pick(VIEWS) + "\"" : "") + (chance(30) ? " displayName=\"${half} view\"" : "") + filters(10) + ">" + elementsOf() + "</customView>";
		}
		case 6:
			return "<feature" + (chance(95) ? " supported=\"" + pick({ "video", "manufacturer", "z-index", "none" }) + "\"" : "") + filters(10) + "><view name=\"detailed\">" + elementsOf() + "</view></feature>";
		default:
		{
			std::string xml = "<view" + filters(8) + (chance(98) ? " name=\"" + pick(VIEWS) + pick({ "", "", ", basic", ",video grid" }) + "\"" : "");
			if (chance(10))
				xml += " extraTransition=\"fade\" extraTransitionSpeed=\"" + pick(VALUES) + "\" extraTransitionDirection=\"vertical\"";
			return xml + ">" + elementsOf() + "</view>";
		}
		}
	}

	std::string madeUpTheme(int level)
	{
		std::string xml = "<theme" + pick({ "", "", " defaultView=\"grid\"", " defaultTransition=\"fade\"" }) + ">";
		if (chance(98))
			xml += "<formatVersion>" + pick({ "3", "4", "6", "6", "7", "7", "7.5", "2.25", "x" }) + "</formatVersion>";
		for (size_t i = 2 + generator() % 8; i > 0; --i)
			xml += part(level);
		return xml + (chance(98) ? "</theme>" : "");
	}

	void testMadeUpThemes(int count)
	{
		const std::string folder = (std::filesystem::temp_directory_path() / ("es-themes-" + std::to_string(getpid()))).string();
		std::filesystem::create_directories(folder);
		const auto write = [&](const std::string& name, const std::string& xml)
		{ std::ofstream(folder + "/" + name, std::ios::binary) << xml; };

		for (int i = 0; i < count; ++i)
		{
			const std::string system = pick(SYSTEMS);
			write("theme.xml", madeUpTheme(0));
			write("part0.xml", madeUpTheme(0));
			write("part1.xml", madeUpTheme(1));
			write("part2.xml", chance(95) ? madeUpTheme(2) : "<other/>");
			write("part3.xml", madeUpTheme(3));
			write("default.xml", madeUpTheme(3));
			write("snes.xml", madeUpTheme(3));
			write("game.xml", madeUpTheme(3));
			ThemeFileCache::getInstance().clear();
			chooseSettings(CHOICES, system);

			Load load{ folder + (chance(99) ? "/theme.xml" : "/no.xml"), system, systemVariables(system), folder + "/game.xml", chance(70) ? pick(VIEWS) : "" };
			compareLoad(load, "theme " + std::to_string(i));
			compareLoad({ madeUpTheme(3), system, {}, "", "", false }, "text " + std::to_string(i));
		}
		std::filesystem::remove_all(folder);
	}

	void testRealTheme(const std::filesystem::path& file, int count)
	{
		isReal = true;
		std::set<std::string> systems(SYSTEMS.cbegin(), SYSTEMS.cend());
		for (const auto& entry : std::filesystem::directory_iterator(file.parent_path()))
			if (entry.is_directory())
				systems.insert(entry.path().filename().string());

		OldThemeData first;
		first.loadFile("snes", {}, file.string());
		takeLog();
		std::vector<std::pair<std::string, std::string>> choices;
		for (const auto& subset : first.mSubsets)
			choices.emplace_back(subset.subset, subset.name);

		const std::vector<std::string> names(systems.cbegin(), systems.cend());
		for (int i = 0; i < count; ++i)
		{
			const std::string& system = names[i % names.size()];
			chooseSettings(choices, system);
			settings["ThemeSet"] = file.parent_path().filename().string();
			compareLoad({ file.string(), system, systemVariables(system), "", "" }, file.string() + ", " + system);
		}
		std::printf("%s: %zu systems, %zu choices\n", file.c_str(), systems.size(), choices.size());
	}
}   // namespace

int main(int argc, char** argv)
{
	if (argc > 2)
		for (int i = 2; i < argc; ++i)
			testRealTheme(argv[i], std::atoi(argv[1]));
	else
		testMadeUpThemes(argc > 1 ? std::atoi(argv[1]) : 1500);

	std::printf("%zu themes (%zu that cannot be used), %zu elements, %zu properties, %zu animations. C++ %.2f s, Rust %.2f s\n", themes, errors, elements / 2, properties / 2, animations, oldTime, newTime);
	if (failures != 0)
	{
		std::fprintf(stderr, "%d failures\n", failures);
		return 1;
	}

	std::printf("All theme tests passed\n");
	return 0;
}
