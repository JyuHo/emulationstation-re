// Reading side of the catalog system files: the helpers merge the base es_systems.cfg with the
// per-system extras in the same order as SystemData, and the writers add one emulator to a system
// entry, copying what the user already had.
#include "catalog/CatalogSystemConfig.h"
#include "catalog/CatalogSystemConfigInternal.h"

#include "utils/StringUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <system_error>

namespace catalog
{
	using detail::loadXml;
	namespace fs = std::filesystem;

	pugi::xml_node addEmulator(pugi::xml_node system, const std::string& id, const std::string& command)
	{
		pugi::xml_node emulators = system.child("emulators");
		if (!emulators)
			emulators = system.append_child("emulators");

		for (auto emulator : emulators.children("emulator"))
		{
			if (id != emulator.attribute("name").value())
				continue;

			// An entry the user already had is not ours: leave its command alone,
			// and do not mark it, so an uninstall does not remove it.
			if (!emulator.attribute("catalog").as_bool())
				return emulator;

			if (!command.empty())
				emulator.attribute("command").set_value(command.c_str());
			return emulator;
		}

		auto emulator = emulators.append_child("emulator");
		emulator.append_attribute("name").set_value(id.c_str());
		emulator.append_attribute("catalog").set_value("true");
		if (!command.empty())
			emulator.append_attribute("command").set_value(command.c_str());
		return emulator;
	}

	pugi::xml_node appendSystem(pugi::xml_node systemList, const std::string& system,
	    const SystemDefinition* definition, pugi::xml_node existing,
	    const std::string& emulatorId, const std::string& command, bool full)
	{
		auto node = systemList.append_child("system");
		node.append_child("name").text().set(system.c_str());

		if (full)
		{
			if (existing)
			{
				for (auto child : existing.children())
				{
					const std::string tag = child.name();
					if (tag == "name" || tag == "emulators")
						continue;
					node.append_copy(child);
				}
			}
			else if (definition)
			{
				node.append_child("fullname").text().set(definition->fullName);
				node.append_child("path").text().set(("~/ROMs/" + system).c_str());
				node.append_child("extension").text().set(definition->extensions);
				node.append_child("command").text().set(command.empty() ? "%EMULATOR% %ROM%" : command.c_str());
				node.append_child("platform").text().set(definition->platform);
				node.append_child("theme").text().set(definition->theme);
			}
		}

		auto emulators = node.append_child("emulators");
		if (existing)
		{
			if (auto old = existing.child("emulators"))
				for (auto emulator : old.children("emulator"))
					emulators.append_copy(emulator);
		}

		addEmulator(node, emulatorId, command);
		return node;
	}

	namespace detail
	{
		namespace fs = std::filesystem;

		std::string readText(const std::string& path)
		{
			std::ifstream in(path, std::ios::binary);
			std::ostringstream out;
			out << in.rdbuf();
			return out.str();
		}

		// Keep the generated-file comment when a file is parsed and saved again.
		bool loadXml(pugi::xml_document& doc, const std::string& path)
		{
			return doc.load_file(path.c_str(), pugi::parse_default | pugi::parse_comments);
		}

		bool isSystemConfig(const fs::path& path)
		{
			auto name = path.filename().string();
			return Utils::String::startsWith(name, "es_systems_") && path.extension() == ".cfg";
		}

		// Same merge as SystemData::loadAdditionnalConfig: an extra replaces the
		// tags it defines, and leaves the other tags of the base entry untouched.
		void mergeSystemNode(pugi::xml_node& dstList, pugi::xml_node srcSystem)
		{
			const std::string name = srcSystem.child("name").text().get();
			if (name.empty())
				return;

			for (auto dstSystem : dstList.children("system"))
			{
				if (name != dstSystem.child("name").text().get())
					continue;

				for (auto child : srcSystem.children())
				{
					const std::string tag = child.name();
					if (tag == "name")
						continue;

					dstSystem.remove_child(tag.c_str());
					if (tag == "emulators" || !std::string(child.text().get()).empty())
						dstSystem.append_copy(child);
				}
				return;
			}

			dstList.append_copy(srcSystem);
		}

		void loadEffectiveSystems(pugi::xml_document& effective, const SystemConfigPaths& paths)
		{
			auto dstList = effective.append_child("systemList");

			auto loadFile = [&](const std::string& path)
			{
				if (path.empty())
					return;

				pugi::xml_document doc;
				if (!loadXml(doc, path))
					return;

				auto srcList = doc.child("systemList");
				if (!srcList)
					return;

				for (auto system : srcList.children("system"))
					mergeSystemNode(dstList, system);
			};

			loadFile(paths.baseConfigPath);

			std::set<std::string> seen;
			for (const auto& root : paths.roots)
			{
				std::error_code ec;
				if (root.empty() || !seen.insert(root).second || !fs::is_directory(root, ec))
					continue;

				for (const auto& entry : fs::directory_iterator(root, ec))
				{
					if (ec)
						break;
					if (entry.is_regular_file(ec) && isSystemConfig(entry.path()))
						loadFile(entry.path().string());
				}
			}
		}

		pugi::xml_node findSystemNode(pugi::xml_node systemList, const std::string& name)
		{
			for (auto system : systemList.children("system"))
				if (name == system.child("name").text().get())
					return system;

			return {};
		}

		bool isGeneratedConfig(const std::string& text)
		{
			return text.find(generatedConfigMarker()) != std::string::npos;
		}

		bool saveSystemConfig(pugi::xml_document& doc, const std::string& path)
		{
			auto tmp = path + ".tmp";
			if (!doc.save_file(tmp.c_str(), "  "))
			{
				std::error_code ec;
				fs::remove(tmp, ec);
				return false;
			}

			std::error_code ec;
			fs::rename(tmp, path, ec);
			if (ec)
			{
				fs::remove(tmp, ec);
				return false;
			}

			return true;
		}

		bool fail(std::string* error, const std::string& message)
		{
			if (error)
				*error = message;
			return false;
		}
	}   // namespace detail

}   // namespace catalog
