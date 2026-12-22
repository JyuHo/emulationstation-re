#include "GamelistRemoteMedia.h"

#include "FileData.h"
#include "romm/RommConfig.h"
#include "utils/StringUtil.h"

// A RomM game not on the device gets its media from RomM's cache at every load: a path saved in
// gamelist.xml may point to a cached file that is gone, or that the server replaced since.
std::map<MetaDataId, std::string> remoteMedia(FileData* file)
{
	std::map<MetaDataId, std::string> media;
	if (file->isRemote())
		for (auto& mdd : MetaDataList::getMDD())
			if (mdd.type == MD_PATH)
				media[mdd.id] = file->getMetadata().get(mdd.id);

	return media;
}

// The gamelist.xml value wins, unless it is another file of RomM's cache
void restoreRemoteMedia(MetaDataList& mdl, const std::map<MetaDataId, std::string>& media)
{
	if (media.empty())
		return;

	std::string cache = Romm::getCacheRoot() + "/";
	for (auto& m : media)
		if (Utils::String::startsWith(mdl.get(m.first), cache))
			mdl.set(m.first, m.second);
}
