#pragma once

#ifndef ES_CUSTOMFEATURES_H
#define ES_CUSTOMFEATURES_H

#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <map>

#include "utils/VectorEx.h"
#include "utils/XmlNode.h"

struct CustomFeatureChoice
{
	std::string name;
	std::string value;
};

// An option of the menus, for the games of an emulator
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

// The options of the files es_features*.cfg, that are read in Rust (rust/es-utils/src/emulator_features.rs)
class CustomFeatures : public VectorEx<CustomFeature>
{
  public:
	static bool loadEsFeaturesFile();

	static bool FeaturesLoaded;

	// The ones that the emulators refer to
	static CustomFeatures SharedFeatures;
	// The ones for all the games
	static CustomFeatures GlobalFeatures;

	static std::map<std::string, EmulatorData> EmulatorFeatures;

  public:
	void sort();

	bool hasFeature(const std::string& name) const;
	bool hasGlobalFeature(const std::string& name) const;

  private:
	static void loadAdditionnalFeatures(Utils::Xml::Node& srcSystems);
	static void loadAdditionalFeaturesFile(Utils::Xml::Node& srcSystems, const std::string& path);
};

class EmulatorFeatures
{
  public:
	// The same numbers as in rust/es-utils/src/emulator_features.rs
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
};

EmulatorFeatures::Features operator|(EmulatorFeatures::Features a, EmulatorFeatures::Features b);
EmulatorFeatures::Features operator&(EmulatorFeatures::Features a, EmulatorFeatures::Features b);

// What an emulator or a core has for the games of one system only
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

#endif   // ES_CUSTOMFEATURES_H
