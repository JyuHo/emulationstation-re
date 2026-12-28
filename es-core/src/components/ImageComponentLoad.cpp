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

#include "resources/TextureResource.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

void ImageComponent::setImage(const char* path, size_t length, bool tile)
{
	mPath = "";
	forgetLoadingTexture();
	if (mTexture != nullptr)
		mTexture->setRequired(false);

	mTexture.reset();

	if (path != nullptr)
	{
		mTexture = TextureResource::get("", tile);
		mTexture->initFromMemory(path, length);
	}

	mTextureLoaded = mTexture != nullptr && mTexture->isLoaded();

	resize();
}

// It would replace the new picture once it is read
void ImageComponent::forgetLoadingTexture()
{
	TextureResource::cancelAsync(mLoadingTexture);
	mLoadingTexture.reset();
}

void ImageComponent::setImage(const std::shared_ptr<TextureResource>& texture)
{
	forgetLoadingTexture();
	if (mTexture != nullptr)
		mTexture->setRequired(false);

	mTexture = texture;
	mTextureLoaded = mTexture != nullptr && mTexture->isLoaded();

	if (isShowing() && mTexture != nullptr)
		mTexture->setRequired(true);

	resize();
}

bool ImageComponent::watchTextureLoading()
{
	if (!mLoadingTextureLoaded && mLoadingTexture && mLoadingTexture->isLoaded())
	{
		if (mTexture != nullptr)
			mTexture->setRequired(false);

		mTexture = mLoadingTexture;
		mTexture->setRequired(isShowing());
		mLoadingTexture.reset();

		resize();
		updateVertices();
		updateColors();

		mLoadingTextureLoaded = true;
		mTextureLoaded = true;
		return true;
	}

	if (mTexture == nullptr)
		return false;

	if (!mTextureLoaded && mTexture->getSize() != Vector2i::Zero())
	{
		mTexture->setRequired(isShowing());

		resize();
		updateVertices();
		updateColors();

		mTextureLoaded = true;

		return true;
	}

	return false;
}

void ImageComponent::fadeIn(bool textureLoaded)
{
	if (!mAllowFading)
		return;

	if (!mForceLoad)
	{
		if (!textureLoaded)
		{
			// Start the fade if this is the first time we've encountered the unloaded texture
			if (!mFading)
			{
				// Start with a zero opacity and flag it as fading
				mFadeOpacity = 0;
				mFading = true;

				updateColors();
			}
		}
		else if (mFading && textureLoaded)
		{
			// The texture is loaded and we need to fade it in. The fade is based on the frame rate
			// and is 1/4 second if running at 60 frames per second although the actual value is not
			// that important
			int opacity = mFadeOpacity + 255 / 10;
			// See if we've finished fading
			if (opacity >= 255)
			{
				mFadeOpacity = 255;
				mFading = false;
			}
			else
			{
				mFadeOpacity = (unsigned char)opacity;
			}

			// Apply the combination of the target opacity and current fade
			updateColors();
		}
	}
}

bool ImageComponent::hasImage()
{
	return (bool)mTexture;
}
