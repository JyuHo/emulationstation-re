#pragma once
#ifndef ES_APP_CATALOG_CATALOG_SYSTEM_CONFIG_INTERNAL_H
#define ES_APP_CATALOG_CATALOG_SYSTEM_CONFIG_INTERNAL_H

#include "catalog/CatalogSystemConfig.h"

#include <pugixml/src/pugixml.hpp>

#include <filesystem>
#include <string>

namespace catalog
{
	// File handling shared by the two halves of the implementation: CatalogSystemConfigXml.cpp
	// parses and merges the system files, CatalogSystemConfigWrite.cpp creates, updates and removes
	// the entries of one emulator. SystemConfigPaths and the XML types come from the public header.
	namespace detail
	{
		// Whole file as text, or an empty string when it cannot be read.
		std::string readText(const std::string& path);

		// Loads a file with its comments, which keeps the generated marker on a rewrite.
		bool loadXml(pugi::xml_document& doc, const std::string& path);

		// "es_systems_<system>.cfg" as found in a config directory?
		bool isSystemConfig(const std::filesystem::path& path);

		// The base config followed by every es_systems_*.cfg of the config roots, merged in the same
		// order as SystemData::loadAdditionnalConfig.
		void loadEffectiveSystems(pugi::xml_document& effective, const SystemConfigPaths& paths);

		// First <system> whose <name> is `name`, or an empty node.
		pugi::xml_node findSystemNode(pugi::xml_node systemList, const std::string& name);

		// Whether the file text carries the marker written at the top of the generated files.
		bool isGeneratedConfig(const std::string& text);

		// Writes through a temporary file so that a crash cannot leave a half-written config.
		bool saveSystemConfig(pugi::xml_document& doc, const std::string& path);

		// Stores `message` in *error when the caller asked for it, and returns false.
		bool fail(std::string* error, const std::string& message);
	}   // namespace detail
}   // namespace catalog

#endif   // ES_APP_CATALOG_CATALOG_SYSTEM_CONFIG_INTERNAL_H
