#pragma once

#include <pugixml/src/pugixml.hpp>

#include <string>
#include <vector>

// Returns the first child with the requested name whose attribute matches one
// of the values, in priority order.
pugi::xml_node findChildByAttributeList(const pugi::xml_node& parent, const std::string& nodeName,
    const std::string& attributeName, const std::vector<std::string>& attributeValues);
