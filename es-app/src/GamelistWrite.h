#pragma once
#ifndef ES_APP_GAMELIST_WRITE_H
#define ES_APP_GAMELIST_WRITE_H

#include <string>

class SystemData;

namespace Utils
{
	namespace Xml
	{
		class Document;
	}
}   // namespace Utils

// Writes a gamelist that was changed, and removes the recovery files it now holds. Logs an error.
void writeGamelist(SystemData* system, const Utils::Xml::Document& document);

// Keeps a copy, "gamelist.xml.damaged", of a gamelist that could not be read to its end. False if it
// cannot be copied: it must not be replaced then.
bool keepDamagedGamelist(const std::string& path);

#endif   // ES_APP_GAMELIST_WRITE_H
