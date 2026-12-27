#include "romm/RommMedia.h"

#include "es_rust.h"
#include "romm/RommConfig.h"
#include "utils/RustText.h"

namespace Romm
{
	const std::vector<MediaInfo>& allMedia()
	{
		static const std::vector<MediaInfo> medias = []
		{
			std::vector<MediaInfo> all;
			es_romm_medias(&all, [](void* all, const EsRommMediaInfo* info)
			    {
				using Utils::RustText::text;
				auto& medias = *static_cast<std::vector<MediaInfo>*>(all);
				medias.push_back({ static_cast<Media>(medias.size()), text(info->key), text(info->label.text), static_cast<MetaDataId>(info->field),
				    text(info->folder), text(info->oldSetting), text(info->suffix), info->isImageOnly, info->canBeImage }); });
			return all;
		}();
		return medias;
	}

	const MediaInfo& mediaInfo(Media type)
	{
		return allMedia()[mediaIndex(type)];
	}

	std::string getMediaCacheDir(const std::string& baseUrl, Media type)
	{
		return getServerCacheDir(baseUrl) + "/" + mediaInfo(type).cacheDir;
	}
}
