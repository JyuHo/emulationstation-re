// Reading of the system files, and merging of the additional ones: an emulator that is installed comes with an
// es_systems_*.cfg that only has what it changes.
#include "SystemConfigFile.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"

using Utils::Xml::Node;

namespace SystemConfigFile
{
	Node read(Utils::Xml::Document& document, const std::string& path)
	{
		const std::string name = Utils::FileSystem::getFileName(path);
		std::string error;
		if (!document.read(path, error))
		{
			LOG(LogError) << "Could not parse " << name << " file!";
			LOG(LogError) << error;
			return {};
		}

		Node systems = document.root().child("systemList");
		if (!systems)
			LOG(LogError) << name << " is missing the <systemList> tag!";

		return systems;
	}

	static Node findSystem(const Node& systems, const std::string& name)
	{
		for (const Node& system : systems.children("system"))
			if (system.child("name").text() == name)
				return system;

		return {};
	}

	void merge(Node& systems, const Node& additional)
	{
		for (const Node& system : additional.children("system"))
		{
			const std::string name = system.child("name").text();
			if (name.empty())
				continue;

			Node existing = findSystem(systems, name);
			if (!existing)
			{
				systems.appendCopy(system);
				continue;
			}

			for (Node child = system.firstChild(); child; child = child.next())
			{
				const std::string tag = child.name();
				if (tag == "name")
					continue;

				existing.child(tag).remove();
				if (tag == "emulators" || !child.text().empty())
					existing.appendCopy(child);
			}
		}
	}
}   // namespace SystemConfigFile
