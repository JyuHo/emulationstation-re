#include "GamelistRemoteMedia.h"

#include "FileData.h"
#include "es_rust_gamelist.h"
#include "romm/RommConfig.h"
#include "utils/RustText.h"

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

	const std::string cache = Romm::getCacheRoot();
	for (auto& m : media)
		if (es_gamelist_media_is_cached(Utils::RustText::view(mdl.get(m.first)), Utils::RustText::view(cache)))
			mdl.set(m.first, m.second);
}
