#pragma once
#ifndef ES_APP_SAVE_STATE_LAYOUTS_H
#define ES_APP_SAVE_STATE_LAYOUTS_H

#include "SaveStateConfig.h"
#include "utils/XmlNode.h"

#include <memory>
#include <string>
#include <vector>

// Where the emulators of a system write their saved states. The rules are in rust/es-utils/src/state_layouts.rs
namespace SaveStateLayouts
{
	struct Emulator
	{
		std::string name;
		std::vector<std::string> cores;
	};

	struct System
	{
		std::string name;
		std::string defaultEmulator;
		std::string defaultCore;
		std::vector<Emulator> emulators;
	};

	// "savestates" is the element of es_savestates.cfg, or none
	std::vector<std::shared_ptr<SaveStateConfig>> read(const System& system, const Utils::Xml::Node& savestates);

	// What ES knows of an emulator without this file
	std::vector<std::shared_ptr<SaveStateConfig>> builtIn(const std::string& emulator);
}   // namespace SaveStateLayouts

#endif   // ES_APP_SAVE_STATE_LAYOUTS_H
