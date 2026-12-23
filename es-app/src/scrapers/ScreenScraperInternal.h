#pragma once

#include "utils/XmlNode.h"

#include <string>
#include <vector>

// Returns the first child with the requested name whose attribute matches one
// of the values, in priority order.
Utils::Xml::Node findChildByAttributeList(const Utils::Xml::Node& parent, const std::string& nodeName,
    const std::string& attributeName, const std::vector<std::string>& attributeValues);
