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
#include "resources/TextureResource.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

void ImageComponent::setImage(const std::string& path, bool tile, const MaxSizeInfo& maxSize, bool checkFileExists, bool allowMultiImagePlaylist)
{
	std::string canonicalPath = (path[0] == '{' ? "" : Utils::FileSystem::getCanonicalPath(path));
	if (!mPath.empty() && mPath == canonicalPath)
		return;

	if (allowMultiImagePlaylist && !canonicalPath.empty())
	{
		auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(canonicalPath));
		if (ext == ".gif" || ext == ".apng")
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
		else if (ext == ".m3u")
		{
			mPath = "";
			setAllowFading(false);
			setPlaylist(std::make_shared<M3uPlaylist>(canonicalPath));
			if (!mPath.empty())
				return;
		}
	}

	mPath = canonicalPath;

	if (mTexture != nullptr)
		mTexture->setRequired(false);

	// If the previous image is in the async queue, remove it
	if (mLoadingTexture && mLoadingTexture.use_count() == 1 && !mLoadingTexture->isLoaded())
		TextureResource::cancelAsync(mLoadingTexture);

	if (mTexture && mTexture.use_count() == 1 && !mTexture->isLoaded())
		TextureResource::cancelAsync(mTexture);

	mLoadingTexture.reset();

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

	if (mPath.empty() || (checkFileExists && !ResourceManager::getInstance()->fileExists(mPath)))
	{
		if (mDefaultPath.empty() || !ResourceManager::getInstance()->fileExists(mDefaultPath))
			mTexture.reset();
		else
			mTexture = TextureResource::get(mDefaultPath, tile, mLinear, mPicture->isLoadedFirst, mDynamic, true, maxSize.empty() ? pDefaultMaxSize : &maxSize, shareId);
	}
	else
	{
		if (mPlaylist != nullptr && mPlaylistCache.find(mPath) != mPlaylistCache.cend())
			mTexture = mPlaylistCache[mPath];
		else
		{
			std::shared_ptr<TextureResource> texture = TextureResource::get(mPath, tile, mLinear, mPicture->isLoadedFirst, mDynamic, true, maxSize.empty() ? pDefaultMaxSize : &maxSize, shareId);

			if (mPlaylist != nullptr)
				mPlaylistCache[mPath] = texture;

			if (mShowing && !mPicture->isLoadedFirst && mDynamic && !mPicture->fades && texture != nullptr && !texture->isLoaded())
			{
				mLoadingTexture = std::move(texture);
				mLoadingTexture->reload();
			}
			else
				mTexture = std::move(texture);
		}
	}

	if (mShowing && mTexture != nullptr)
	{
		mTexture->reload();
		mTexture->setRequired(true);
	}

	// The new texture may have loaded meanwhile (a small file, a loader thread faster than this
	// function): use it now. Marking it loaded without using it left the previous image shown for
	// good, as watchTextureLoading only takes a texture still marked as loading.
	mLoadingTextureLoaded = false;
	if (mLoadingTexture != nullptr && mLoadingTexture->isLoaded())
		watchTextureLoading();

	mTextureLoaded = mTexture != nullptr && mTexture->isLoaded();

	if (mLoadingTexture == nullptr && !getTargetSize().empty())
		resize();
}
