// The C++ code that es-utils/src/emulator_features.rs replaced.
#include "reference/OldCustomFeatures.h"

#include "Log.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <utility>

namespace OldFeatures
{
bool CustomFeatures::FeaturesLoaded = false;

CustomFeatures CustomFeatures::GlobalFeatures;
CustomFeatures CustomFeatures::SharedFeatures;
std::map<std::string, EmulatorData> CustomFeatures::EmulatorFeatures;

void CustomFeatures::sort()
{
	// std::sort is not always keeping the original sequence, when elements equals. Use stable_sort
	std::stable_sort(begin(), end(), [](const auto& feat1, const auto& feat2)
	    { return feat1.order < feat2.order; });
}

bool CustomFeatures::hasFeature(const std::string& name) const
{
	return any([name](const auto& x)
	    { return x.value == name; });
}

bool CustomFeatures::hasGlobalFeature(const std::string& name) const
{
	return any([name](const auto& x)
	    { return x.value == name || x.value == "global." + name; });
}

// Builds a CustomFeature from a <feature> element. The XML attributes are all
// optional; the factory only rejects entries that cannot produce a usable
// setting (no choices and no preset).
namespace
{
	// Copy the presentation and dependency attributes. They are used by the
	// menus to group the feature, order it, or hide it when a setting is off.
	void applyCommonAttributes(const Utils::Xml::Node& featureNode, CustomFeature& feature)
	{
		if (featureNode.hasAttribute("submenu"))
			feature.submenu = featureNode.attribute("submenu");

		if (featureNode.hasAttribute("preset"))
			feature.preset = featureNode.attribute("preset");

		if (featureNode.hasAttribute("preset-parameters"))
			feature.preset_parameters = featureNode.attribute("preset-parameters");

		if (featureNode.hasAttribute("group"))
			feature.group = featureNode.attribute("group");

		if (featureNode.hasAttribute("order"))
			feature.order = Utils::String::toInteger(featureNode.attribute("order"));

		if (featureNode.hasAttribute("requires"))
			feature.requiredSetting = featureNode.attribute("requires");
	}

	// Every <choice> becomes a selectable value. When the value attribute is
	// omitted, the name is normalized so it can be stored in the configuration.
	void loadChoices(const Utils::Xml::Node& featureNode, CustomFeature& feature)
	{
		for (const auto& value : featureNode.children("choice"))
		{
			if (!value.hasAttribute("name"))
				continue;

			CustomFeatureChoice cv;
			cv.name = value.attribute("name");

			if (value.hasAttribute("value"))
				cv.value = value.attribute("value");
			else
				cv.value = Utils::String::replace(cv.name, " ", "_");

			feature.choices.push_back(cv);
		}
	}
}   // namespace

bool CustomFeatures::loadFeatureNode(const Utils::Xml::Node& featureNode, CustomFeature& feature)
{
	// The name is mandatory; the stored value defaults to the name with spaces
	// replaced by underscores.
	if (!featureNode.hasAttribute("name"))
		return false;

	CustomFeature feat;
	feat.name = featureNode.attribute("name");

	if (featureNode.hasAttribute("description"))
		feat.description = featureNode.attribute("description");

	applyCommonAttributes(featureNode, feat);

	if (featureNode.hasAttribute("value"))
		feat.value = featureNode.attribute("value");
	else
		feat.value = Utils::String::replace(feat.name, " ", "_");

	loadChoices(featureNode, feat);

	// A feature without choices is only meaningful when it applies a preset.
	if (feat.choices.size() == 0 && feat.preset.empty())
		return false;

	feature = std::move(feat);
	return true;
}

CustomFeatures CustomFeatures::loadCustomFeatures(const Utils::Xml::Node& node)
{
	CustomFeatures ret;

	// The features attribute references shared features by value; only the
	// shared declarations carry the description, choices and order.
	if (node.hasAttribute("features"))
	{
		auto features = node.attribute("features");
		for (const auto& name : Utils::String::split(features, ','))
		{
			std::string featureValue = Utils::String::trim(name);

			auto it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
			    { return x.value == featureValue; });
			if (it != SharedFeatures.cend())
				ret.push_back(*it);
		}
	}

	Utils::Xml::Node customFeatures = node.child("features");
	if (!customFeatures)
		customFeatures = node;

	for (Utils::Xml::Node featureNode = customFeatures.firstChild(); featureNode; featureNode = featureNode.next())
	{
		std::string name = featureNode.name();
		if (name == "sharedFeature")
		{
			CustomFeature shared;
			if (loadSharedFeature(featureNode, shared))
				ret.push_back(shared);

			continue;
		}

		if (name != "feature")
			continue;

		CustomFeature feat;
		if (loadFeatureNode(featureNode, feat))
			ret.push_back(feat);
	}

	return ret;
}

bool CustomFeatures::loadSharedFeature(const Utils::Xml::Node& featureNode, CustomFeature& feature)
{
	// A shared reference can target the feature name or its value; the local
	// node may override the presentation attributes but not the choices.
	auto it = SharedFeatures.cend();

	if (featureNode.hasAttribute("name"))
	{
		std::string featureName = featureNode.attribute("name");
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureName](const CustomFeature& x)
		    { return x.name == featureName; });
	}

	if (it == SharedFeatures.cend() && featureNode.hasAttribute("value"))
	{
		std::string featureValue = featureNode.attribute("value");
		it = std::find_if(SharedFeatures.cbegin(), SharedFeatures.cend(), [featureValue](const CustomFeature& x)
		    { return x.value == featureValue; });
	}

	if (it == SharedFeatures.cend())
		return false;

	feature = *it;

	if (featureNode.hasAttribute("submenu"))
		feature.submenu = featureNode.attribute("submenu");

	if (featureNode.hasAttribute("preset"))
		feature.preset = featureNode.attribute("preset");

	if (featureNode.hasAttribute("preset-parameters"))
		feature.preset_parameters = featureNode.attribute("preset-parameters");

	if (featureNode.hasAttribute("group"))
		feature.group = featureNode.attribute("group");

	if (featureNode.hasAttribute("order"))
		feature.order = Utils::String::toInteger(featureNode.attribute("order"));

	if (featureNode.hasAttribute("requires"))
		feature.requiredSetting = featureNode.attribute("requires");

	return true;
}

void CustomFeatures::loadCore(EmulatorData& emul, const Utils::Xml::Node& coreNode, const std::string& coreName)
{
	EmulatorFeatures::Features coreFeatures = coreNode.hasAttribute("features") ? EmulatorFeatures::parseFeatures(coreNode.attribute("features")) : EmulatorFeatures::Features::none;
	CustomFeatures customCoreFeatures = loadCustomFeatures(coreNode);

	if (customCoreFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		coreFeatures = coreFeatures | EmulatorFeatures::Features::autosave;

	bool coreFound = false;
	for (auto& core : emul.cores)
	{
		if (core.name != coreName)
			continue;

		coreFound = true;
		core.features = core.features | coreFeatures;

		for (const auto& feat : customCoreFeatures)
			core.customFeatures.push_back(feat);
	}

	if (!coreFound)
	{
		CoreData core;
		core.name = coreName;
		core.features = coreFeatures;
		core.customFeatures = std::move(customCoreFeatures);
		emul.cores.push_back(core);
	}

	loadCoreSystems(emul, coreNode, coreName);
}

void CustomFeatures::loadCoreSystems(EmulatorData& emul, const Utils::Xml::Node& coreNode, const std::string& coreName)
{
	// Systems can be grouped under <systems> or listed directly under the core.
	Utils::Xml::Node systemsNode = coreNode.child("systems");
	if (!systemsNode)
		systemsNode = coreNode;

	for (const auto& systemNode : systemsNode.children("system"))
	{
		if (!systemNode.hasAttribute("name"))
			continue;

		std::string systemNames = systemNode.attribute("name");
		for (const auto& tmpSystemName : Utils::String::split(systemNames, ','))
			loadCoreSystem(emul, systemNode, coreName, Utils::String::trim(tmpSystemName));
	}
}

void CustomFeatures::loadCoreSystem(EmulatorData& emul, const Utils::Xml::Node& systemNode, const std::string& coreName, const std::string& systemName)
{
	EmulatorFeatures::Features systemFeatures = systemNode.hasAttribute("features") ? EmulatorFeatures::parseFeatures(systemNode.attribute("features")) : EmulatorFeatures::Features::none;
	CustomFeatures customSystemFeatures = loadCustomFeatures(systemNode);

	if (customSystemFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		systemFeatures = systemFeatures | EmulatorFeatures::Features::autosave;

	if (systemFeatures == EmulatorFeatures::Features::none && customSystemFeatures.size() == 0)
		return;

	for (auto& core : emul.cores)
	{
		if (core.name != coreName)
			continue;

		bool systemFound = false;
		for (auto& systemFeature : core.systemFeatures)
		{
			if (systemFeature.name != systemName)
				continue;

			systemFound = true;
			systemFeature.features = systemFeature.features | systemFeatures;

			for (const auto& feat : customSystemFeatures)
				systemFeature.customFeatures.push_back(feat);
		}

		if (!systemFound)
		{
			SystemFeature sysF;
			sysF.name = systemName;
			sysF.features = systemFeatures;
			sysF.customFeatures = customSystemFeatures;
			core.systemFeatures.push_back(sysF);
		}
	}
}

void CustomFeatures::loadEmulatorFeatures(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	EmulatorFeatures::Features emulatorFeatures = EmulatorFeatures::Features::none;
	CustomFeatures customEmulatorFeatures = loadCustomFeatures(emulator);

	// A shared autosave feature is reported even when the emulator also
	// declares its own feature list.
	if (customEmulatorFeatures.any([](const auto& x)
	        { return x.value == "autosave"; }))
		emulatorFeatures = emulatorFeatures | EmulatorFeatures::Features::autosave;

	if (!emulator.hasAttribute("features") && customEmulatorFeatures.size() == 0)
		return;

	if (emulator.hasAttribute("features"))
		emulatorFeatures = EmulatorFeatures::parseFeatures(emulator.attribute("features"));

	emul.features = emul.features | emulatorFeatures;
	for (const auto& feat : customEmulatorFeatures)
		emul.customFeatures.push_back(feat);
}

void CustomFeatures::loadEmulatorCores(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	// The <cores> wrapper is optional: without it, <core> nodes sit directly
	// below the <emulator> element.
	Utils::Xml::Node coresNode = emulator.child("cores");
	if (!coresNode)
		coresNode = emulator;

	for (const auto& coreNode : coresNode.children("core"))
	{
		if (!coreNode.hasAttribute("name"))
			continue;

		std::string coreNames = coreNode.attribute("name");
		for (const auto& tmpCoreName : Utils::String::split(coreNames, ','))
			loadCore(emul, coreNode, Utils::String::trim(tmpCoreName));
	}
}

void CustomFeatures::importXmlElements(const Utils::Xml::Node& from, const std::string& elementName, Utils::Xml::Node& to, const std::string& remplacementKey)
{
	// Each matching source element either replaces the destination element that
	// carries the same key, or is appended when no replacement key is used.
	for (const auto& element : from.children(elementName))
	{
		if (!remplacementKey.empty())
		{
			const std::string key = element.attribute(remplacementKey);
			if (key.empty())
				continue;

			for (auto& old : to.children(elementName))
			{
				if (old.attribute(remplacementKey) != key)
					continue;

				old.remove();
				break;
			}
		}

		to.appendCopy(element);
	}
}

void CustomFeatures::loadEmulatorSystems(EmulatorData& emul, const Utils::Xml::Node& emulator)
{
	// Emulator-level systems complement the systems declared below each core;
	// the <systems> wrapper is optional.
	Utils::Xml::Node systemsNode = emulator.child("systems");
	if (!systemsNode)
		systemsNode = emulator;

	for (const auto& systemNode : systemsNode.children("system"))
	{
		if (!systemNode.hasAttribute("name"))
			continue;

		std::string systemNames = systemNode.attribute("name");
		for (const auto& tmpSystemName : Utils::String::split(systemNames, ','))
			loadEmulatorSystem(emul, systemNode, Utils::String::trim(tmpSystemName));
	}
}

void CustomFeatures::loadEmulatorSystem(EmulatorData& emul, const Utils::Xml::Node& systemNode, const std::string& systemName)
{
	EmulatorFeatures::Features systemFeatures = systemNode.hasAttribute("features") ? EmulatorFeatures::parseFeatures(systemNode.attribute("features")) : EmulatorFeatures::Features::none;
	CustomFeatures customSystemFeatures = loadCustomFeatures(systemNode);

	bool systemFound = false;
	for (auto& systemFeature : emul.systemFeatures)
	{
		if (systemFeature.name != systemName)
			continue;

		systemFound = true;
		systemFeature.features = systemFeature.features | systemFeatures;

		for (const auto& feat : customSystemFeatures)
			systemFeature.customFeatures.push_back(feat);
	}

	if (!systemFound)
	{
		SystemFeature sysF;
		sysF.name = systemName;
		sysF.features = systemFeatures;
		sysF.customFeatures = std::move(customSystemFeatures);
		emul.systemFeatures.push_back(sysF);
	}
}

void CustomFeatures::loadAdditionnalFeatures(Utils::Xml::Node& srcSystems)
{
	std::vector<std::string> rootPaths = { Paths::getConfigPath(), Paths::getEmulationStationPath() };
	rootPaths.insert(rootPaths.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
	rootPaths.insert(rootPaths.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());

	// Every es_features_*.cfg file found next to the main file extends the
	// feature database; duplicates are merged by their key attribute.
	for (const auto& rootPath : VectorHelper::distinct(rootPaths, [](const auto& x)
	         { return x; }))
		for (const auto& customPath : Utils::FileSystem::getDirContent(rootPath, false, false))
			loadAdditionalFeaturesFile(srcSystems, customPath);
}

void CustomFeatures::loadAdditionalFeaturesFile(Utils::Xml::Node& srcSystems, const std::string& path)
{
	if (Utils::FileSystem::getExtension(path) != ".cfg" || !Utils::String::startsWith(Utils::FileSystem::getFileName(path), "es_features_"))
		return;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Could not parse " << Utils::FileSystem::getFileName(path) << " file!";
		return;
	}

	Utils::Xml::Node systemList = doc.root().child("features");
	if (!systemList)
	{
		LOG(LogError) << Utils::FileSystem::getFileName(path) << " is missing the <features> tag !";
		return;
	}

	mergeSharedFeatures(srcSystems, systemList);
	mergeGlobalFeatures(srcSystems, systemList);

	// import emulators
	importXmlElements(systemList, "emulator", srcSystems);
}

void CustomFeatures::mergeSharedFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList)
{
	Utils::Xml::Node sharedFeaturesToAdd = systemList.child("sharedFeatures");
	if (!sharedFeaturesToAdd)
		return;

	Utils::Xml::Node sharedFeatures = srcSystems.child("sharedFeatures");
	if (sharedFeatures)
		importXmlElements(sharedFeaturesToAdd, "feature", sharedFeatures, "value");
	else
		srcSystems.appendCopy(sharedFeaturesToAdd);
}

void CustomFeatures::mergeGlobalFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList)
{
	// Global features can reference shared features; both element names are
	// merged so an override file can replace either form.
	Utils::Xml::Node globalFeaturesToAdd = systemList.child("globalFeatures");
	if (!globalFeaturesToAdd)
		return;

	Utils::Xml::Node globalFeatures = srcSystems.child("globalFeatures");
	if (!globalFeatures)
	{
		srcSystems.appendCopy(globalFeaturesToAdd);
		return;
	}

	importXmlElements(globalFeaturesToAdd, "sharedFeature", globalFeatures, "value");
	importXmlElements(globalFeaturesToAdd, "feature", globalFeatures, "value");
}

bool CustomFeatures::loadEsFeaturesFile()
{
	EmulatorFeatures.clear();
	FeaturesLoaded = false;

	GlobalFeatures.clear();
	SharedFeatures.clear();

	std::string path = Paths::findSystemFile("es_features.cfg");
	if (path.empty())
		return false;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Could not parse es_features.cfg file!";
		LOG(LogError) << error;
		return false;
	}

	Utils::Xml::Node systemList = doc.root().child("features");
	if (!systemList)
	{
		LOG(LogError) << "es_features.cfg is missing the <features> tag!";
		return false;
	}

	loadAdditionnalFeatures(systemList);

	// Shared features are parsed first because both the global features and the
	// references found on emulators/cores/systems resolve against them.
	Utils::Xml::Node sharedFeatures = systemList.child("sharedFeatures");
	if (sharedFeatures)
		SharedFeatures = loadCustomFeatures(sharedFeatures);

	Utils::Xml::Node globalFeatures = systemList.child("globalFeatures");
	if (globalFeatures)
	{
		GlobalFeatures = loadCustomFeatures(globalFeatures);
		GlobalFeatures.sort();
	}

	FeaturesLoaded = true;

	for (const auto& emulator : systemList.children("emulator"))
	{
		if (emulator.hasAttribute("name"))
			loadEmulator(emulator);
	}

	return true;
}

void CustomFeatures::loadEmulator(const Utils::Xml::Node& emulator)
{
	std::string emulatorNames = emulator.attribute("name");
	for (const auto& tmpName : Utils::String::split(emulatorNames, ','))
	{
		std::string emulatorName = Utils::String::trim(tmpName);

		auto it = EmulatorFeatures.find(emulatorName);
		if (it == EmulatorFeatures.cend())
		{
			EmulatorData emul;
			emul.name = emulatorName;
			it = EmulatorFeatures.emplace(emulatorName, emul).first;
		}

		auto& emul = it->second;
		if (emul.name != emulatorName)
			continue;

		// Emulator capabilities, then its cores and the systems declared either
		// directly on the emulator or below each core.
		loadEmulatorFeatures(emul, emulator);
		loadEmulatorCores(emul, emulator);
		loadEmulatorSystems(emul, emulator);
	}
}

EmulatorFeatures::Features operator|(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

EmulatorFeatures::Features operator&(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}

EmulatorFeatures::Features EmulatorFeatures::parseFeatures(const std::string& features)
{
	EmulatorFeatures::Features ret = EmulatorFeatures::Features::none;

	for (const auto& name : Utils::String::split(features, ','))
	{
		std::string trim = Utils::String::trim(name);

		// Emulator-level capabilities are always read, even when a shared
		// feature happens to use the same value.
		static const std::map<std::string, EmulatorFeatures::Features> alwaysFlags = {
			{ "autosave", EmulatorFeatures::Features::autosave },
			{ "netplay", EmulatorFeatures::Features::netplay },
			{ "cheevos", EmulatorFeatures::Features::cheevos },
			{ "padtokeyboard", EmulatorFeatures::Features::padTokeyboard },
			{ "joystick2pad", EmulatorFeatures::Features::padTokeyboard }
		};

		auto always = alwaysFlags.find(trim);
		if (always != alwaysFlags.end())
		{
			ret = ret | always->second;
			continue;
		}

		// A shared feature with the same value overrides the generic options;
		// the shared declaration carries its own set of choices.
		if (CustomFeatures::SharedFeatures.any([trim](const auto& x)
		        { return x.value == trim; }))
			continue;

		static const std::map<std::string, EmulatorFeatures::Features> optionFlags = {
			{ "ratio", EmulatorFeatures::Features::ratio },
			{ "rewind", EmulatorFeatures::Features::rewind },
			{ "smooth", EmulatorFeatures::Features::smooth },
			{ "shaders", EmulatorFeatures::Features::shaders },
			{ "videofilters", EmulatorFeatures::Features::videofilters },
			{ "pixel_perfect", EmulatorFeatures::Features::pixel_perfect },
			{ "decoration", EmulatorFeatures::Features::decoration },
			{ "latency_reduction", EmulatorFeatures::Features::latency_reduction },
			{ "game_translation", EmulatorFeatures::Features::game_translation },
			{ "fullboot", EmulatorFeatures::Features::fullboot },
			{ "emulated_wiimotes", EmulatorFeatures::Features::emulated_wiimotes },
			{ "screen_layout", EmulatorFeatures::Features::screen_layout },
			{ "internal_resolution", EmulatorFeatures::Features::internal_resolution },
			{ "videomode", EmulatorFeatures::Features::videomode },
			{ "colorization", EmulatorFeatures::Features::colorization },
			{ "autocontrollers", EmulatorFeatures::Features::autocontrollers }
		};

		auto option = optionFlags.find(trim);
		if (option != optionFlags.end())
			ret = ret | option->second;
	}

	return ret;
}
}   // namespace OldFeatures
