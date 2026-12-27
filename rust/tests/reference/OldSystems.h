#pragma once
#ifndef ES_TESTS_OLD_SYSTEMS_H
#define ES_TESTS_OLD_SYSTEMS_H

// The C++ code that es-utils/src/systems.rs replaced, from SystemDataLoadSystem.cpp, CollectionSystemSort.cpp and
// CollectionSystemCore.cpp. The sorts are stable: the order of equal systems was the one of std::sort

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#define readList(x) Utils::String::splitAny(x, " \t\r\n,", true)

namespace OldSystems
{
	inline const uint32_t PLATFORM_UNKNOWN = es_platform_from_name(Utils::RustText::view("unknown"));
	inline const uint32_t PLATFORM_IGNORE = es_platform_from_name(Utils::RustText::view("ignore"));
	inline const uint32_t IMAGEVIEWER = es_platform_from_name(Utils::RustText::view("imageviewer"));

	struct SystemMetadata
	{
		std::string name;
		std::string fullName;
		std::string themeFolder;
		std::string manufacturer;
		int releaseYear = 0;
		std::string hardwareType;
	};

	struct CoreData
	{
		std::string name;
		bool netplay = false;
		bool isDefault = false;
		std::string customCommandLine;
		std::vector<std::string> incompatibleExtensions;
		int features = 0;
	};

	struct EmulatorData
	{
		std::string name;
		std::vector<CoreData> cores;
		std::string customCommandLine;
		std::vector<std::string> incompatibleExtensions;
		int features = 0;
	};

	struct System
	{
		SystemMetadata md;
		std::string path;
		std::string cmd;
		std::string group;
		std::set<std::string> extensions;
		std::set<uint32_t> platformIds;
		std::vector<std::string> unknownPlatforms;
		std::vector<EmulatorData> systemEmulators;
		bool collection = false;

		const SystemMetadata& getSystemMetadata() const { return md; }
		const std::string& getName() const { return md.name; }
		const std::string& getFullName() const { return md.fullName; }
		bool isCollection() const { return collection; }
	};

	// SystemData::loadSystem, until the folder of the games is looked at
	inline System load(const Utils::Xml::Node& system)
	{
		std::string path, cmd;
		std::vector<std::string> unknownPlatforms;

		path = system.child("path").text();

		SystemMetadata md;
		md.name = system.child("name").text();
		md.fullName = system.child("fullname").text();
		md.manufacturer = system.child("manufacturer").text();
		md.releaseYear = Utils::String::toInteger(system.child("release").text());
		md.hardwareType = system.child("hardware").text();
		md.themeFolder = system.child("theme").text();
		if (md.themeFolder.empty())
			md.themeFolder = md.name;

		// convert extensions list from a string into a vector of strings
		std::set<std::string> extensions;
		for (const auto& ext : readList(system.child("extension").text()))
		{
			std::string extlow = Utils::String::toLower(ext);
			if (extensions.find(extlow) == extensions.cend())
				extensions.insert(extlow);
		}

		cmd = system.child("command").text();

		// platform id list
		std::string platformList = system.child("platform").text();
		std::vector<std::string> platformStrs = readList(platformList);
		std::set<uint32_t> platformIds;
		for (auto it = platformStrs.cbegin(); it != platformStrs.cend(); it++)
		{
			const char* str = it->c_str();

			const uint32_t platformId = es_platform_from_name(Utils::RustText::view(str));
			if (platformId == PLATFORM_IGNORE)
			{
				// when platform is ignore, do not allow other platforms
				platformIds.clear();

				if (md.name == "imageviewer")
					platformIds.insert(IMAGEVIEWER);
				else
					platformIds.insert(platformId);

				break;
			}

			// if there appears to be an actual platform ID supplied but it didn't match the list, warn
			if (platformId != PLATFORM_UNKNOWN)
				platformIds.insert(platformId);
			else if (str != nullptr && str[0] != '\0' && platformId == PLATFORM_UNKNOWN)
				unknownPlatforms.push_back(str);
		}
		// Emulators and cores
		std::vector<EmulatorData> systemEmulators;

		Utils::Xml::Node emulatorsNode = system.child("emulators");
		if (!emulatorsNode)
			emulatorsNode = system;

		if (emulatorsNode)
		{
			for (const auto& emuNode : emulatorsNode.children("emulator"))
			{
				EmulatorData emulatorData;
				emulatorData.name = emuNode.attribute("name");
				emulatorData.customCommandLine = emuNode.attribute("command");
				emulatorData.features = 0;

				if (!emuNode.attribute("incompatible_extensions").empty())
				{
					for (const auto& ext : readList(emuNode.attribute("incompatible_extensions")))
					{
						std::string extlow = Utils::String::toLower(ext);
						if (std::find(emulatorData.incompatibleExtensions.cbegin(), emulatorData.incompatibleExtensions.cend(), extlow) == emulatorData.incompatibleExtensions.cend())
							emulatorData.incompatibleExtensions.push_back(extlow);
					}
				}

				Utils::Xml::Node coresNode = emuNode.child("cores");
				if (!coresNode)
					coresNode = emuNode;

				if (coresNode)
				{
					for (const auto& coreNode : coresNode.children("core"))
					{
						CoreData core;
						core.name = coreNode.attribute("name");
						if (core.name.empty())
							core.name = coreNode.text();
						core.netplay = coreNode.attribute("netplay") == "true";
						core.isDefault = coreNode.attribute("default") == "true";

						if (!coreNode.attribute("incompatible_extensions").empty())
						{
							for (const auto& ext : readList(coreNode.attribute("incompatible_extensions")))
							{
								std::string extlow = Utils::String::toLower(ext);
								if (std::find(core.incompatibleExtensions.cbegin(), core.incompatibleExtensions.cend(), extlow) == core.incompatibleExtensions.cend())
									core.incompatibleExtensions.push_back(extlow);
							}
						}

						core.features = 0;
						core.customCommandLine = coreNode.attribute("command");

						emulatorData.cores.push_back(core);
					}
				}

				systemEmulators.push_back(emulatorData);
			}
		}

		return { md, path, cmd, system.child("group").text(), extensions, platformIds, unknownPlatforms, systemEmulators };
	}

	inline bool systemByAlphaSort(const System* sys1, const System* sys2)
	{
		std::string name1 = Utils::String::toUpper(sys1->getFullName());
		std::string name2 = Utils::String::toUpper(sys2->getFullName());
		return name1.compare(name2) < 0;
	}

	inline bool systemByManufacurerSort(const System* sys1, const System* sys2)
	{
		// Move collection at End
		if (sys1->isCollection() != sys2->isCollection())
			return sys2->isCollection();

		// Move custom collections before auto collections
		if (sys1->isCollection() && sys2->isCollection())
		{
			std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
			std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);

			if (hw1 != hw2)
				return hw1.compare(hw2) >= 0;
		}

		// Order by manufacturer
		std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().manufacturer);
		std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().manufacturer);

		if (mf1 != mf2)
			return mf1.compare(mf2) < 0;

		// Then by release date
		if (sys1->getSystemMetadata().releaseYear < sys2->getSystemMetadata().releaseYear)
			return true;
		else if (sys1->getSystemMetadata().releaseYear > sys2->getSystemMetadata().releaseYear)
			return false;

		// Then by name
		std::string name1 = Utils::String::toUpper(sys1->getName());
		std::string name2 = Utils::String::toUpper(sys2->getName());
		return name1.compare(name2) < 0;
	}

	inline bool systemBySubgroupSort(const System* sys1, const System* sys2)
	{
		// Move collection at End
		if (sys1->isCollection() != sys2->isCollection())
			return sys2->isCollection();

		// Move custom collections before auto collections
		if (sys1->isCollection() && sys2->isCollection())
		{
			std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
			std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);

			if (hw1 != hw2)
				return hw1.compare(hw2) >= 0;
		}

		// Order by manufacturer
		std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().manufacturer);
		std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().manufacturer);

		if (mf1 != mf2)
			return mf1.compare(mf2) < 0;

		// Order by hardware
		if (!sys1->isCollection() || !sys2->isCollection())
		{
			std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
			std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
			if (hw1 != hw2)
				return hw1.compare(hw2) < 0;
		}

		// Then by release date
		if (sys1->getSystemMetadata().releaseYear < sys2->getSystemMetadata().releaseYear)
			return true;
		else if (sys1->getSystemMetadata().releaseYear > sys2->getSystemMetadata().releaseYear)
			return false;

		// Then by name
		std::string name1 = Utils::String::toUpper(sys1->getName());
		std::string name2 = Utils::String::toUpper(sys2->getName());
		return name1.compare(name2) < 0;
	}

	inline bool systemByReleaseDate(const System* sys1, const System* sys2)
	{
		// Order by hardware
		int mf1 = sys1->getSystemMetadata().releaseYear;
		int mf2 = sys2->getSystemMetadata().releaseYear;
		if (mf1 != mf2)
			return mf1 < mf2;

		// Move collection at Begin
		if (sys1->isCollection() != sys2->isCollection())
			return !sys2->isCollection();

		// Then by name
		std::string name1 = Utils::String::toUpper(sys1->getName());
		std::string name2 = Utils::String::toUpper(sys2->getName());
		return name1.compare(name2) < 0;
	}

	inline bool systemByHardwareSort(const System* sys1, const System* sys2)
	{
		// Move collection at End
		if (sys1->isCollection() != sys2->isCollection())
			return sys2->isCollection();

		// Order by hardware
		std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
		std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
		if (mf1 != mf2)
			return mf1.compare(mf2) < 0;

		// Then by name
		std::string name1 = Utils::String::toUpper(sys1->getName());
		std::string name2 = Utils::String::toUpper(sys2->getName());
		return name1.compare(name2) < 0;
	}

	inline bool systemByHardwareYearSort(const System* sys1, const System* sys2)
	{
		// Move collection at End
		if (sys1->isCollection() != sys2->isCollection())
			return sys2->isCollection();

		// Order by hardware
		std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
		std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
		if (mf1 != mf2)
			return mf1.compare(mf2) < 0;

		// Then by year
		int y1 = sys1->getSystemMetadata().releaseYear;
		int y2 = sys2->getSystemMetadata().releaseYear;
		return y1 < y2;
	}

	// CollectionSystemManager::updateSystemsList
	inline void sortSystems(std::vector<const System*>& systems, const std::string& sortMode, bool hasManufacturers, bool hasAllSystems)
	{
		bool sortByManufacturer = hasManufacturers && sortMode == "manufacturer";
		bool sortByHardware = hasManufacturers && sortMode == "hardware";
		bool sortByHardwareYear = hasManufacturers && sortMode == "hardware-year";
		bool sortByReleaseDate = hasManufacturers && sortMode == "releaseDate";
		bool sortBySubgroup = hasManufacturers && sortMode == "subgroup";

		if (!hasAllSystems)
		{
			if (!sortMode.empty() && !sortByManufacturer && !sortByHardware && !sortByHardwareYear && !sortByReleaseDate && !sortBySubgroup)
				std::stable_sort(systems.begin(), systems.end(), systemByAlphaSort);
			return;
		}

		if (!sortMode.empty())
		{
			if (sortByManufacturer)
				std::stable_sort(systems.begin(), systems.end(), systemByManufacurerSort);
			else if (sortByHardware)
				std::stable_sort(systems.begin(), systems.end(), systemByHardwareSort);
			else if (sortByHardwareYear)
				std::stable_sort(systems.begin(), systems.end(), systemByHardwareYearSort);
			else if (sortByReleaseDate)
				std::stable_sort(systems.begin(), systems.end(), systemByReleaseDate);
			else if (sortBySubgroup)
				std::stable_sort(systems.begin(), systems.end(), systemBySubgroupSort);

			// Move RetroPie / Retrobat system to end
			for (auto sysIt = systems.cbegin(); sysIt != systems.cend();)
			{
				if ((*sysIt)->getName() == "retropie" || (*sysIt)->getName() == "retrobat")
				{
					const System* retroPieSystem = (*sysIt);
					sysIt = systems.erase(sysIt);
					systems.push_back(retroPieSystem);
					break;
				}
				else
					sysIt++;
			}
		}
	}
}   // namespace OldSystems

#endif   // ES_TESTS_OLD_SYSTEMS_H
