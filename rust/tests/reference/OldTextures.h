#pragma once
// The C++ code that es-utils/src/textures.rs replaced: TextureDataSize.cpp, and parts of TextureData.cpp and
// TextureDataImage.cpp. A reload of the texture is only counted.

#include "OldPictures.h"

#include <algorithm>

struct OldTexture
{
	MaxSizeInfo mMaxSize = MaxSizeInfo::Empty;
	Vector2i mSize = Vector2i::Zero();
	Vector2f mPhysicalSize = Vector2f::Zero();
	Vector2f mScalableMinimumSize = Vector2f::Zero();
	Vector2i screen = Vector2i::Zero();
	bool mScalable = false;
	bool loaded = false;
	int reloads = 0;

	size_t memory(bool accountForMipmaps) const
	{
		const size_t width = mSize.x() > 0 ? static_cast<size_t>(mSize.x()) : 0;
		const size_t height = mSize.y() > 0 ? static_cast<size_t>(mSize.y()) : 0;
		const size_t baseSize = width * height * 4;

		size_t textureSize = baseSize;
		if (accountForMipmaps && width > 0 && height > 0)
		{
			textureSize = 0;
			size_t levelWidth = width;
			size_t levelHeight = height;
			while (true)
			{
				textureSize += levelWidth * levelHeight * 4;
				if (levelWidth == 1 && levelHeight == 1)
					break;
				levelWidth = std::max<size_t>(1, levelWidth / 2);
				levelHeight = std::max<size_t>(1, levelHeight / 2);
			}
		}
		return textureSize;
	}

	bool usesLimit()
	{
		const MaxSizeInfo maxSize(screen.x(), screen.y(), false);
		return !mMaxSize.empty() && mMaxSize.x() < maxSize.x() && mMaxSize.y() < maxSize.y();
	}

	void setMaxSize(const MaxSizeInfo& maxSize)
	{
		if (mPhysicalSize.empty())
		{
			// Keep a larger pending request while the source size is unknown.
			if (mMaxSize.empty() || maxSize.x() > mMaxSize.x() || maxSize.y() > mMaxSize.y() || maxSize.externalZoom() != mMaxSize.externalZoom())
				mMaxSize = maxSize;
		}
		else
		{
			auto imageSize = Vector2i((int)Math::round(mPhysicalSize.x()), Math::round(mPhysicalSize.y()));

			Vector2i value = OldPictures::adjustPictureSize(imageSize, Vector2i(mMaxSize.x(), mMaxSize.y()), mMaxSize.externalZoom());
			Vector2i newVal = OldPictures::adjustPictureSize(imageSize, Vector2i(maxSize.x(), maxSize.y()), maxSize.externalZoom());

			if (newVal.x() > value.x() || newVal.y() > value.y())
				mMaxSize = maxSize;
		}
	}

	bool isMaxSizeValid()
	{
		if (mSize.empty() || mPhysicalSize.empty())
			return true;

		if (mMaxSize.empty())
			return true;

		if ((int)Math::round(mPhysicalSize.x()) == mSize.x() && (int)Math::round(mPhysicalSize.y()) == mSize.y())
			return true;

		if ((int)mMaxSize.x() <= mSize.x() || (int)mMaxSize.y() <= mSize.y())
			return true;

		if (mPhysicalSize.x() <= mSize.x() || mPhysicalSize.y() <= mSize.y())
			return true;

		return false;
	}

	bool rasterizeAt(float width, float height)
	{
		int h = (int)Math::round(height);
		int w = (int)Math::round(width);

		if (mScalable)
		{
			const Vector2f size = loaded ? mPhysicalSize : mScalableMinimumSize;
			if ((int)Math::round(size.y()) < h && (int)Math::round(size.x()) != w)
			{
				if (height >= mScalableMinimumSize.y())
					mScalableMinimumSize = Vector2f(width, height);

				if (!loaded)
					return true;

				++reloads;
				return true;
			}
		}
		else if (!mMaxSize.empty() && h < screen.y() && w < screen.x())
		{
			// before the first decode, only the requested bounds are known
			if (mSize.empty())
			{
				if (w <= mMaxSize.x() || h <= mMaxSize.y())
					return false;

				mMaxSize = MaxSizeInfo(w, h, mMaxSize.externalZoom());
				return true;
			}

			if (mSize.y() < h && mSize.x() < w && (int)Math::round(mPhysicalSize.y()) >= h && (int)Math::round(mPhysicalSize.x()) > w)
			{
				mMaxSize = MaxSizeInfo(w, h, mMaxSize.externalZoom());

				if (!loaded)
					return true;

				++reloads;
				return true;
			}
		}

		return false;
	}
};
