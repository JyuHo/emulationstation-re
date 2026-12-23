#include "scrapers/ScreenScraperInternal.h"

Utils::Xml::Node findChildByAttributeList(const Utils::Xml::Node& parent, const std::string& nodeName,
    const std::string& attributeName, const std::vector<std::string>& attributeValues)
{
	const auto nodes = parent.children(nodeName);
	for (const auto& value : attributeValues)
		for (const auto& node : nodes)
			if (node.attribute(attributeName) == value)
				return node;

	return {};
}
