// The host that gives the media paths of the games of a system to the random playlist of Rust.
#include "SystemRandomPlaylistHost.h"

#include "FileData.h"
#include "SystemRandomPlaylist.h"
#include "utils/RustText.h"

namespace
{
	const std::vector<FileData*>& filesOf(void* context)
	{
		return *static_cast<const std::vector<FileData*>*>(context);
	}

	size_t fileCount(void* context)
	{
		return filesOf(context).size();
	}

	void media(void* context, size_t file, uint8_t kind, void* out, EsAppend append)
	{
		const std::vector<FileData*>& files = filesOf(context);
		if (file >= files.size() || files[file] == nullptr)
			return;

		FileData* data = files[file];
		std::string path;
		switch (static_cast<SystemRandomPlaylist::PlaylistType>(kind))
		{
		case SystemRandomPlaylist::IMAGE:
			path = data->getImagePath();
			break;
		case SystemRandomPlaylist::THUMBNAIL:
			path = data->getThumbnailPath();
			break;
		case SystemRandomPlaylist::MARQUEE:
			path = data->getMarqueePath();
			break;
		case SystemRandomPlaylist::FANART:
			path = data->getMetadata(MetaDataId::FanArt);
			break;
		case SystemRandomPlaylist::TITLESHOT:
			path = data->getMetadata(MetaDataId::TitleShot);
			break;
		case SystemRandomPlaylist::VIDEO:
			path = data->getVideoPath();
			break;
		}
		append(out, reinterpret_cast<const uint8_t*>(path.data()), path.size());
	}
}   // namespace

EsRandomPlaylistMediaHost randomPlaylistMediaHost(const std::vector<FileData*>& files)
{
	return { const_cast<std::vector<FileData*>*>(&files), fileCount, media };
}
