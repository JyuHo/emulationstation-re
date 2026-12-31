#include "romm/RommMediaCacheInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <string>
#include <vector>

namespace Romm
{
	namespace detail
	{
		using Utils::RustText::views;

		std::vector<Media> fetchedTypes(const RommConfig& config, int image)
		{
			uint8_t wanted[(size_t)Media::Count] = {};
			for (const MediaInfo& media : allMedia())
				wanted[mediaIndex(media.type)] = config.fetchesFromLibrary(media.type) ? 1 : 0;

			std::vector<Media> types;
			es_romm_media_wanted_types(wanted, image, &types, [](void* out, int32_t kind)
			    { static_cast<std::vector<Media>*>(out)->push_back(static_cast<Media>(kind)); });
			return types;
		}

		void missingTypes(const std::vector<Media>& types, const RemoteGame& remote, const std::string& baseUrl,
		    std::vector<Media>& missing)
		{
			std::vector<std::string> directories;
			std::vector<std::string> files;
			std::vector<int32_t> typeValues;
			directories.reserve(types.size());
			files.reserve(types.size());
			typeValues.reserve(types.size());
			for (Media type : types)
			{
				const size_t i = mediaIndex(type);
				directories.push_back(getMediaCacheDir(baseUrl, type));
				files.push_back(remote.mediaFile[i]);
				typeValues.push_back(static_cast<int32_t>(type));
			}
			const std::vector<EsText> dirViews = views(directories);
			const std::vector<EsText> fileViews = views(files);
			es_romm_media_missing_types(typeValues.data(), typeValues.size(), { dirViews.data(), dirViews.size() },
			    { fileViews.data(), fileViews.size() },
			    [](EsText path) noexcept
			    { return Utils::FileSystem::exists(Utils::RustText::text(path), false); }, &missing,
			    [](void* out, int32_t kind)
			    { static_cast<std::vector<Media>*>(out)->push_back(static_cast<Media>(kind)); });
		}
	}   // namespace detail
}   // namespace Romm
