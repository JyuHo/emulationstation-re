#pragma once
#ifndef ES_APP_GAMELIST_REMOTE_MEDIA_H
#define ES_APP_GAMELIST_REMOTE_MEDIA_H

#include "MetaData.h"

#include <map>
#include <string>

class FileData;

// RomM games not on the device: the media paths the catalog set before gamelist.xml is read, and
// their return where gamelist.xml names another file of RomM's cache.
std::map<MetaDataId, std::string> remoteMedia(FileData* file);
void restoreRemoteMedia(MetaDataList& mdl, const std::map<MetaDataId, std::string>& media);

#endif   // ES_APP_GAMELIST_REMOTE_MEDIA_H
