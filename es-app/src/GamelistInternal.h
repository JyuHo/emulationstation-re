#pragma once
#ifndef ES_APP_GAMELIST_INTERNAL_H
#define ES_APP_GAMELIST_INTERNAL_H

#include "MetaData.h"
#include "utils/XmlDocument.h"

#include <set>
#include <string>

class FileData;
class SystemData;

// Directory where the per-game recovery XML files of one system are written.
std::string getGamelistRecoveryPath(SystemData* system);
void clearTemporaryGamelistRecovery(SystemData* system);

// Helpers shared by the gamelist files: a FileData node is written back to XML, and a media path
// recorded in a gamelist is checked and removed (or resolved from the conventional layouts) when
// the cleanup rewrites the file.
bool addFileDataNode(Utils::Xml::Node& parent, FileData* file, const char* tag, SystemData* system, bool fullPaths = false);
bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths);

// Resolves a missing media path of one metadata: returns true when the node changed.
bool resolveMissingMedia(Utils::Xml::Node fileNode, Utils::Xml::Node mddPath, const MetaDataDecl& mdd,
    FileData* file, SystemData* system, const std::string& gamePath, std::set<std::string>& knownMedias);

#endif   // ES_APP_GAMELIST_INTERNAL_H
