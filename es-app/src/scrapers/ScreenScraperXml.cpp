#include "scrapers/ScreenScraperInternal.h"

#include <cstring>

pugi::xml_node findChildByAttributeList(const pugi::xml_node& parent, const std::string& nodeName,
    const std::string& attributeName, const std::vector<std::string>& attributeValues)
{
	for (const auto& value : attributeValues)
		for (pugi::xml_node node : parent.children(nodeName.c_str()))
			if (std::strcmp(node.attribute(attributeName.c_str()).value(), value.c_str()) == 0)
				return node;

	return pugi::xml_node(nullptr);
}
