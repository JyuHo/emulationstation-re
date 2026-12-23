#pragma once
#ifndef ES_APP_API_SYSTEM_XML_H
#define ES_APP_API_SYSTEM_XML_H

// The XML that the scripts of the system write.

#include "utils/XmlDocument.h"

#include <string>
#include <vector>

namespace ApiSystemXml
{
	// Reads the lines of a script, and gives the element that has the list. Logs an error and gives no element,
	// that has no children, if they are not right
	Utils::Xml::Node parse(Utils::Xml::Document& document, const std::vector<std::string>& lines, const std::string& tag);
}   // namespace ApiSystemXml

#endif   // ES_APP_API_SYSTEM_XML_H
