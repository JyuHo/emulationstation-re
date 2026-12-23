// Merging of the additional system files: an emulator that is installed comes with an es_systems_*.cfg that only
// has what it changes. The emulator catalog does the same to know what is there.
#include "SystemConfigMerge.h"

using Utils::Xml::Node;

namespace SystemConfigFile
{
	Node findSystem(const Node& systems, const std::string& name)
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
