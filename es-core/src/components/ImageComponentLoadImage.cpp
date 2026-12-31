// Texture loading for ImageComponent.
//
// Images can come from a path (including animated GIF/APNG and m3u
// playlists), from an encoded memory buffer, or from an already resolved
// texture resource. Loading may be asynchronous, so this file also tracks
// the pending texture, watches for its completion and fades it in. The
// playlist and visibility hooks live here because they drive which texture
// is requested next.
//
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

void ImageComponent::setImage(const std::string& path, bool tile, const MaxSizeInfo& maxSize, bool checkFileExists, bool allowMultiImagePlaylist)
{
	std::string canonicalPath = es_image_is_template_path(Utils::RustText::view(path)) ? "" : Utils::FileSystem::getCanonicalPath(path);
	if (!mPath.empty() && mPath == canonicalPath)
		return;

	if (allowMultiImagePlaylist && !canonicalPath.empty())
	{
		const std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(canonicalPath));
		const uint8_t kind = es_image_playlist_kind(Utils::RustText::view(ext));
		if (kind == 1)
		{
			int totalFrames, frameTime;
			if (ImageIO::getMultiBitmapInformation(canonicalPath, totalFrames, frameTime) && totalFrames > 0)
			{
				mPath = "";
				mPicture->isLoadedFirst = true;   // Disable async for animated gifs

				setAllowFading(false);
				setPlaylist(std::make_shared<AnimatedGifPlaylist>(canonicalPath, totalFrames, frameTime));
				if (!mPath.empty())
					return;
			}
		}
		else if (kind == 2)
		{
			mPath = "";
			setAllowFading(false);
			setPlaylist(std::make_shared<M3uPlaylist>(canonicalPath));
			if (!mPath.empty())
				return;
		}
	}

	mPath = canonicalPath;

	es_picture_leave(state());

	MaxSizeInfo defMaxSize = MaxSizeInfo::Empty;
	MaxSizeInfo* pDefaultMaxSize = nullptr;
	if (maxSize.empty())
	{
		defMaxSize = getMaxSizeInfo();
		pDefaultMaxSize = defMaxSize.empty() ? nullptr : &defMaxSize;
	}

	std::string shareId;

	if (!mSharedTexture)
	{
		shareId = getTag();   // Use tag ( element name ) as the share id -> It can be shared only with elements with same exact name

		if (shareId.empty())
		{
			uintptr_t intAddress = reinterpret_cast<uintptr_t>(this);
			shareId = std::to_string(intAddress);
		}
	}

	const MaxSizeInfo* limit = maxSize.empty() ? pDefaultMaxSize : &maxSize;
	const uint8_t load = es_image_load_file_choice(Utils::RustText::view(mPath), checkFileExists, Utils::RustText::view(mDefaultPath),
	    mPlaylist != nullptr && mPlaylistCache.contains(mPath), nullptr,
	    [](void*, EsText candidate) -> bool
	    { return ResourceManager::getInstance()->fileExists(Utils::RustText::text(candidate)); });

	std::shared_ptr<TextureResource> texture;
	bool canWait = false;
	if (load == 1)
		texture = TextureResource::get(mDefaultPath, tile, mLinear, mPicture->isLoadedFirst, mDynamic, true, limit, shareId);
	else if (load == 2)
		texture = mPlaylistCache[mPath];
	else if (load == 3)
	{
		texture = TextureResource::get(mPath, tile, mLinear, mPicture->isLoadedFirst, mDynamic, true, limit, shareId);
		if (mPlaylist != nullptr)
			mPlaylistCache[mPath] = texture;

		canWait = es_image_can_wait(mPicture->isLoadedFirst, mDynamic, mPicture->fades);
	}

	if (es_picture_show(state(), TextureResource::handle(texture), canWait))
		updateLayout();

	if (!es_picture_is_waiting(state()) && !getTargetSize().empty())
		resize();
}
