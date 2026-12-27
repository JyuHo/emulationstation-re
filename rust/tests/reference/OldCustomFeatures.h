#pragma once
#ifndef ES_REFERENCE_OLD_CUSTOM_FEATURES_H
#define ES_REFERENCE_OLD_CUSTOM_FEATURES_H

#include "utils/VectorEx.h"
#include "utils/XmlNode.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

// The C++ code that es-utils/src/emulator_features.rs replaced.
namespace OldFeatures
{
struct CustomFeatureChoice
{
	std::string name;
	std::string value;
};

struct CustomFeature
{
	CustomFeature()
	{
		order = 0;
	}

	std::string name;
	std::string value;
	std::string description;
	std::string submenu;
	std::string preset;
	std::string preset_parameters;

	std::string group;
	int order;

	// batocera.conf key written by the system when the feature is supported
	std::string requiredSetting;

	std::vector<CustomFeatureChoice> choices;

	bool isAvailable() const;
	std::vector<CustomFeatureChoice> availableChoices() const;
};

struct EmulatorData;

class CustomFeatures : public VectorEx<CustomFeature>
{
  public:
	static bool loadEsFeaturesFile();

	static bool FeaturesLoaded;

	static CustomFeatures SharedFeatures;
	static CustomFeatures GlobalFeatures;

	static std::map<std::string, EmulatorData> EmulatorFeatures;

  public:
	void sort();

	bool hasFeature(const std::string& name) const;
	bool hasGlobalFeature(const std::string& name) const;

  private:
	static CustomFeatures loadCustomFeatures(const Utils::Xml::Node& node);
	static bool loadSharedFeature(const Utils::Xml::Node& featureNode, CustomFeature& feature);
	static bool loadFeatureNode(const Utils::Xml::Node& featureNode, CustomFeature& feature);

	static void loadAdditionnalFeatures(Utils::Xml::Node& srcSystems);
	static void loadAdditionalFeaturesFile(Utils::Xml::Node& srcSystems, const std::string& path);
	static void mergeSharedFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList);
	static void mergeGlobalFeatures(Utils::Xml::Node& srcSystems, const Utils::Xml::Node& systemList);

	static void importXmlElements(const Utils::Xml::Node& from, const std::string& elementName, Utils::Xml::Node& to, const std::string& remplacementKey = "");

	static void loadEmulator(const Utils::Xml::Node& emulator);
	static void loadEmulatorFeatures(EmulatorData& emul, const Utils::Xml::Node& emulator);
	static void loadEmulatorCores(EmulatorData& emul, const Utils::Xml::Node& emulator);
	static void loadCore(EmulatorData& emul, const Utils::Xml::Node& coreNode, const std::string& coreName);
	static void loadCoreSystems(EmulatorData& emul, const Utils::Xml::Node& coreNode, const std::string& coreName);
	static void loadCoreSystem(EmulatorData& emul, const Utils::Xml::Node& systemNode, const std::string& coreName, const std::string& systemName);
	static void loadEmulatorSystems(EmulatorData& emul, const Utils::Xml::Node& emulator);
	static void loadEmulatorSystem(EmulatorData& emul, const Utils::Xml::Node& systemNode, const std::string& systemName);
};

class EmulatorFeatures
{
  public:
	enum Features
	{
		none = 0,
		ratio = 1,
		rewind = 2,
		smooth = 4,
		shaders = 8,
		pixel_perfect = 16,
		decoration = 32,
		latency_reduction = 64,
		game_translation = 128,
		autosave = 256,
		netplay = 512,
		fullboot = 1024,
		emulated_wiimotes = 2048,
		screen_layout = 4096,
		internal_resolution = 8192,
		videomode = 16384,
		colorization = 32768,
		padTokeyboard = 65536,
		cheevos = 131072,
		autocontrollers = 262144,
		videofilters = 524288,

		all = 0x0FFFFFFF
	};

	static Features parseFeatures(const std::string& features);
};

EmulatorFeatures::Features operator|(EmulatorFeatures::Features a, EmulatorFeatures::Features b);
EmulatorFeatures::Features operator&(EmulatorFeatures::Features a, EmulatorFeatures::Features b);

struct SystemFeature
{
	SystemFeature()
	{
		features = EmulatorFeatures::Features::none;
	}

	std::string name;
	EmulatorFeatures::Features features;
	CustomFeatures customFeatures;
};

struct CoreData
{
	CoreData()
	{
		netplay = false;
		isDefault = false;
		features = EmulatorFeatures::Features::none;
	}

	std::string name;
	bool netplay;
	bool isDefault;

	std::string customCommandLine;
	CustomFeatures customFeatures;
	std::vector<std::string> incompatibleExtensions;

	EmulatorFeatures::Features features;

	std::vector<SystemFeature> systemFeatures;
};

struct EmulatorData
{
	EmulatorData()
	{
		features = EmulatorFeatures::Features::none;
	}

	std::string name;
	std::vector<CoreData> cores;

	std::string customCommandLine;
	CustomFeatures customFeatures;
	std::vector<std::string> incompatibleExtensions;

	EmulatorFeatures::Features features;

	std::vector<SystemFeature> systemFeatures;
};
}   // namespace OldFeatures

#endif   // ES_REFERENCE_OLD_CUSTOM_FEATURES_H
