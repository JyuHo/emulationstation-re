// Reading side of the catalog system files: the helpers merge the base es_systems.cfg with the
// per-system extras in the same order as SystemData, and the writers add one emulator to a system
// entry, copying what the user already had.
#include "catalog/CatalogSystemConfig.h"
#include "catalog/CatalogSystemConfigInternal.h"

#include "SystemConfigMerge.h"
#include "utils/StringUtil.h"

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <system_error>

namespace catalog
{
	using Utils::Xml::Node;
	namespace fs = std::filesystem;

	Node addEmulator(Node system, const std::string& id, const std::string& command)
	{
		Node emulators = system.child("emulators");
		if (!emulators)
			emulators = system.appendChild("emulators");

		for (Node& emulator : emulators.children("emulator"))
		{
			if (id != emulator.attribute("name"))
				continue;

			// An entry the user already had is not ours: leave its command alone,
			// and do not mark it, so an uninstall does not remove it.
			if (emulator.booleanAttribute("catalog") && !command.empty())
				emulator.setAttribute("command", command);
			return emulator;
		}

		Node emulator = emulators.appendChild("emulator");
		emulator.addAttribute("name", id);
		emulator.addAttribute("catalog", "true");
		if (!command.empty())
			emulator.addAttribute("command", command);
		return emulator;
	}

	Node appendSystem(Node systemList, const std::string& system,
	    const SystemDefinition* definition, const Node& existing,
	    const std::string& emulatorId, const std::string& command, bool full)
	{
		Node node = systemList.appendChild("system");
		node.appendChild("name").setText(system);

		if (full && existing)
		{
			for (Node child = existing.firstChild(); child; child = child.next())
				if (child.name() != "name" && child.name() != "emulators")
					node.appendCopy(child);
		}
		else if (full && definition)
		{
			node.appendChild("fullname").setText(definition->fullName);
			node.appendChild("path").setText("~/ROMs/" + system);
			node.appendChild("extension").setText(definition->extensions);
			node.appendChild("command").setText(command.empty() ? "%EMULATOR% %ROM%" : command);
			node.appendChild("platform").setText(definition->platform);
			node.appendChild("theme").setText(definition->theme);
		}

		Node emulators = node.appendChild("emulators");
		for (const Node& emulator : existing.child("emulators").children("emulator"))
			emulators.appendCopy(emulator);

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
		bool loadXml(Utils::Xml::Document& doc, const std::string& path)
		{
			std::string error;
			return doc.read(path, error, true);
		}

		bool isSystemConfig(const fs::path& path)
		{
			auto name = path.filename().string();
			return Utils::String::startsWith(name, "es_systems_") && path.extension() == ".cfg";
		}

		void loadEffectiveSystems(Utils::Xml::Document& effective, const SystemConfigPaths& paths)
		{
			Node systems = effective.root().appendChild("systemList");

			auto loadFile = [&](const std::string& path)
			{
				Utils::Xml::Document doc;
				if (!path.empty() && loadXml(doc, path))
					SystemConfigFile::merge(systems, doc.root().child("systemList"));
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

		bool isGeneratedConfig(const std::string& text)
		{
			return text.find(generatedConfigMarker()) != std::string::npos;
		}

		bool saveSystemConfig(const Utils::Xml::Document& doc, const std::string& path)
		{
			return doc.save(path, false, "  ");
		}

		bool fail(std::string* error, const std::string& message)
		{
			if (error)
				*error = message;
			return false;
		}
	}   // namespace detail

}   // namespace catalog
