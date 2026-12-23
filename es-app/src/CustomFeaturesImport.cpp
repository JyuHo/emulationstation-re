#include "CustomFeatures.h"

void CustomFeatures::importXmlElements(const Utils::Xml::Node& from, const std::string& elementName, Utils::Xml::Node& to, const std::string& remplacementKey)
{
	// Each matching source element either replaces the destination element that
	// carries the same key, or is appended when no replacement key is used.
	for (const auto& element : from.children(elementName))
	{
		if (!remplacementKey.empty())
		{
			const std::string key = element.attribute(remplacementKey);
			if (key.empty())
				continue;

			for (auto& old : to.children(elementName))
			{
				if (old.attribute(remplacementKey) != key)
					continue;

				old.remove();
				break;
			}
		}

		to.appendCopy(element);
	}
}
