#include "CustomFeatures.h"

void CustomFeatures::importXmlElements(pugi::xml_node& from, const std::string& elementName, pugi::xml_node& to, const std::string& remplacementKey)
{
	// Each matching source element either replaces the destination element that
	// carries the same key, or is appended when no replacement key is used.
	for (pugi::xml_node system = from.child(elementName.c_str()); system; system = system.next_sibling(elementName.c_str()))
	{
		if (!remplacementKey.empty())
		{
			if (!system.attribute(remplacementKey.c_str()))
				continue;

			std::string name = system.attribute(remplacementKey.c_str()).as_string();
			if (name.empty())
				continue;

			for (pugi::xml_node& srcSystem : to.children())
			{
				if (std::string(srcSystem.name()) != elementName)
					continue;

				std::string srcName = srcSystem.attribute(remplacementKey.c_str()).as_string();
				if (srcName != name)
					continue;

				srcSystem.remove_child(srcSystem);
				break;
			}
		}

		to.append_copy(system);
	}
}
