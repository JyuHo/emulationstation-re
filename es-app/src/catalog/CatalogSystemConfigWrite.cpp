// Writing side of the catalog system files: one file per system is created or updated when an
// emulator is installed, and the entries the catalog added are removed (with the file itself when
// it was generated) when it is uninstalled.
#include "catalog/CatalogSystemConfig.h"
#include "catalog/CatalogSystemConfigInternal.h"
#include "SystemConfigMerge.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

namespace catalog
{
	using detail::fail;
	using detail::isGeneratedConfig;
	using detail::isSystemConfig;
	using detail::loadEffectiveSystems;
	using detail::loadXml;
	using detail::readText;
	using detail::saveSystemConfig;
	using SystemConfigFile::findSystem;
	using Utils::Xml::Document;
	using Utils::Xml::Node;
	namespace fs = std::filesystem;

	bool writeSystemConfigs(const Emulator& emulator, const InstalledItem& item,
	    const SystemConfigPaths& paths, std::string* error)
	{
		if (error)
			error->clear();

		const std::string command = buildEmulatorCommand(item);

		Document effective;
		loadEffectiveSystems(effective, paths);
		auto effectiveList = effective.root().child("systemList");

		std::error_code ec;
		fs::create_directories(paths.configDir, ec);
		if (ec)
			return fail(error, "cannot create " + paths.configDir);

		for (const auto& system : emulator.systems)
		{
			if (!isSafeSystemName(system))
				continue;

			const SystemDefinition* definition = findSystemDefinition(system);
			auto effectiveSystem = findSystem(effectiveList, system);
			const bool hasSystem = effectiveSystem.child("path") && effectiveSystem.child("extension");
			auto path = (fs::path(paths.configDir) / systemConfigFileName(system)).string();

			Document out;
			Node outList;
			Node target;
			const bool newFile = !fs::exists(path, ec);

			// The user already has this emulator in the effective system: the
			// catalog install will still be preferred by es-launcher, so there
			// is no file to create for it.
			if (newFile && effectiveSystem)
			{
				bool userEmulator = false;
				for (auto entry : effectiveSystem.child("emulators").children("emulator"))
					if (emulator.id == entry.attribute("name") && !entry.booleanAttribute("catalog"))
						userEmulator = true;

				if (userEmulator)
					continue;
			}

			if (!newFile)
			{
				if (!loadXml(out, path))
					return fail(error, "cannot parse " + path);

				outList = out.root().child("systemList");
				if (!outList)
					return fail(error, path + " has no <systemList>");

				target = findSystem(outList, system);
			}
			else
			{
				outList = out.root().appendChild("systemList");
			}

			if (!target)
			{
				if (!hasSystem && !definition)
					continue;

				// A generated file only needs <name> and <emulators> when the
				// base config already has the system: the merge keeps its path,
				// extensions, platform and theme.
				target = appendSystem(outList, system, definition,
				    hasSystem ? effectiveSystem : Node(),
				    emulator.id, command, !hasSystem);
			}
			else
			{
				addEmulator(target, emulator.id, command);
			}

			if (newFile)
				out.root().prependComment(generatedConfigMarker() + ". Remove this file to customize it.");

			if (!hasSystem && definition && !paths.homePath.empty())
				fs::create_directories(fs::path(paths.homePath) / "ROMs" / system, ec);

			if (!saveSystemConfig(out, path))
				return fail(error, "cannot write " + path);
		}

		return true;
	}

	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir,
	    std::string* error)
	{
		if (error)
			error->clear();

		std::error_code ec;
		if (!fs::is_directory(configDir, ec))
			return true;

		for (const auto& entry : fs::directory_iterator(configDir, ec))
		{
			if (ec)
				return fail(error, "cannot read " + configDir);
			if (!entry.is_regular_file(ec) || !isSystemConfig(entry.path()))
				continue;

			const auto path = entry.path().string();
			const std::string text = readText(path);
			if (text.find("catalog=\"true\"") == std::string::npos)
				continue;

			Document doc;
			if (!loadXml(doc, path))
				return fail(error, "cannot parse " + path);

			auto list = doc.root().child("systemList");
			if (!list)
				return fail(error, path + " has no <systemList>");

			bool changed = false;
			for (auto system : list.children("system"))
			{
				auto emulators = system.child("emulators");
				if (!emulators)
					continue;

				for (Node& emulator : emulators.children("emulator"))
				{
					if (emulatorId != emulator.attribute("name") || !emulator.booleanAttribute("catalog"))
						continue;

					emulator.remove();
					changed = true;
				}
			}

			if (!changed)
				continue;

			if (isGeneratedConfig(text))
			{
				bool remaining = false;
				for (auto system : list.children("system"))
					for (auto emulator : system.child("emulators").children("emulator"))
						if (emulator.booleanAttribute("catalog"))
							remaining = true;

				if (!remaining)
				{
					fs::remove(path, ec);
					if (ec)
						return fail(error, "cannot remove " + path);
					continue;
				}
			}

			if (!saveSystemConfig(doc, path))
				return fail(error, "cannot write " + path);
		}

		return true;
	}
}   // namespace catalog
