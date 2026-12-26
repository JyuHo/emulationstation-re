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

#include <utility>

void ImageComponent::setPlaylist(std::shared_ptr<IPlaylist> playList)
{
	mPlaylistCache.clear();
	mPlaylist = std::move(playList);
	if (mPlaylist == nullptr)
		return;

	auto image = mPlaylist->getNextItem();
	if (!image.empty())
		setImage(image);
	else if (!mDefaultPath.empty())
		setImage("");
}

void ImageComponent::onShow()
{
	mPlaylistTimer = 0;

	if (!isShowing() && mPlaylist != nullptr && !mPath.empty() && mPlaylist->getRotateOnShow())
	{
		auto item = mPlaylist->getNextItem();
		if (!item.empty())
			setImage(item);   // , false, getMaxSizeInfo(), true, false);
	}

	GuiComponent::onShow();

	if (mTexture != nullptr)
	{
		mTexture->reload();
		mTexture->setRequired(true);
	}
}

void ImageComponent::onHide()
{
	if (mTexture)
		mTexture->setRequired(false);

	if (mShowing)
	{
		if (mLoadingTexture)
		{
			int count = mLoadingTexture.use_count();
			if (count == 1 && !mLoadingTexture->isLoaded())
				TextureResource::cancelAsync(mLoadingTexture);
		}

		if (mTexture)
		{
			int count = mTexture.use_count();
			if (count == 1 && !mTexture->isLoaded())
				TextureResource::cancelAsync(mTexture);
		}
	}

	GuiComponent::onHide();
}

void ImageComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	watchTextureLoading();   // Required when preloading

	if (mPlaylist && isShowing())
	{
		mPlaylistTimer += deltaTime;

		if (mPlaylistTimer >= mPlaylist->getDelay())
		{
			auto item = mPlaylist->getNextItem();
			if (!item.empty())
			{
				// LOG(LogDebug) << "getNextItem: " << item;
				setImage(item);   // , false, getMaxSizeInfo(), true, false);
			}

			mPlaylistTimer = 0.0;
		}
	}
}

bool ImageComponent::isTiled()
{
	return mTexture != nullptr && mTexture->isTiled();
}
