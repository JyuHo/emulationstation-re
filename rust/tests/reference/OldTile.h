#pragma once

// The C++ code of GridTileSelect.cpp, GridTileResize.cpp and GridTileRender.cpp before the Rust port, for grid_tile_parity_tests.cpp.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector4f.h"

#include <algorithm>
#include <string>

namespace OldTile
{
	inline unsigned int mixColors(unsigned int first, unsigned int second, float percent)
	{
		unsigned int result = 0;
		for (int shift = 24; shift >= 0; shift -= 8)
		{
			const unsigned char a = (first >> shift) & 0xFF;
			const unsigned char b = (second >> shift) & 0xFF;
			const unsigned char mixed = (unsigned char)(a * (1.0 - percent) + b * percent);
			result |= (unsigned int)mixed << shift;
		}
		return result;
	}

	template <typename Vector>
	Vector mixVectors(const Vector& def, const Vector& sel, float percent, int count)
	{
		bool isSame = true;
		for (int i = 0; i < count; ++i)
			isSame = isSame && def[i] == sel[i];
		if (isSame || percent == 0)
			return def;
		if (percent == 1)
			return sel;

		Vector result = def;
		for (int i = 0; i < count; ++i)
			result[i] = def[i] * (1.0 - percent) + sel[i] * percent;
		return result;
	}

	inline float mixFloat(float def, float sel, float percent)
	{
		if (def == sel || percent == 0)
			return def;
		if (percent == 1)
			return sel;
		return def * (1.0 - percent) + sel * percent;
	}

	struct Image
	{
		bool Loaded = false;
		Vector2f pos = Vector2f(0.5f, 0.5f);
		Vector2f size = Vector2f(1.0f, 1.0f);
		Vector2f origin = Vector2f(0.5f, 0.5f);
		Vector2f reflexion = Vector2f(0.0f, 0.0f);
		unsigned int color = 0xFFFFFFFF;
		unsigned int colorEnd = 0xFFFFFFFF;
		std::string sizeMode = "maxSize";
		int customShader = 0;   // the look it comes from
		float roundCorners = 0;

		void mixProperties(const Image& def, const Image& sel, float percent)
		{
			if (!def.Loaded)
				return;

			pos = mixVectors(def.pos, sel.pos, percent, 2);
			size = mixVectors(def.size, sel.size, percent, 2);
			origin = mixVectors(def.origin, sel.origin, percent, 2);
			color = mixColors(def.color, sel.color, percent);
			colorEnd = mixColors(def.colorEnd, sel.colorEnd, percent);
			reflexion = mixVectors(def.reflexion, sel.reflexion, percent, 2);
			roundCorners = mixFloat(def.roundCorners, sel.roundCorners, percent);

			customShader = percent >= 0.02f ? sel.customShader : def.customShader;
		}
	};

	struct Text
	{
		bool Loaded = false;
		bool Visible = false;
		Vector2f pos = Vector2f(-1, -1);
		Vector2f size = Vector2f(1.0f, 0.30f);
		unsigned int color = 0xFFFFFFFF;
		unsigned int backColor = 0;
		unsigned int glowColor = 0;
		float glowSize = 0;
		float fontSize = 0;
		bool autoScroll = false;

		void mixProperties(const Text& def, const Text& sel, float percent)
		{
			if (!def.Loaded)
				return;

			pos = mixVectors(def.pos, sel.pos, percent, 2);
			size = mixVectors(def.size, sel.size, percent, 2);
			color = mixColors(def.color, sel.color, percent);
			backColor = mixColors(def.backColor, sel.backColor, percent);
			glowColor = mixColors(def.glowColor, sel.glowColor, percent);
			glowSize = mixFloat(def.glowSize, sel.glowSize, percent);
			fontSize = mixFloat(def.fontSize, sel.fontSize, percent);
		}
	};

	struct Properties
	{
		Vector2f Size;
		Vector4f Padding = Vector4f(16.0f, 16.0f, 16.0f, 16.0f);
		std::string SelectionMode;
		Text Label;
		Image Images[5];
		int look = 0;
	};

	struct Tile
	{
		Properties mDefaultProperties;
		Properties mSelectedProperties;
		Properties mVideoPlayingProperties;
		Properties mMixedProperties;
		bool mLabelMerged = false;
		bool mIsDefaultImage = false;
		bool mSelected = false;
		float mSelectedZoomPercent = 1.0f;
		Vector2f mAnimPosition = Vector2f(0, 0);
		Vector2f mPosition = Vector2f(0, 0);

		bool hasVideo = false;
		bool isPlaying = false;
		bool isFading = false;
		float fade = 0;
		bool ALLOWANIMATIONS = true;

		Vector2f mSize = Vector2f(0, 0);
		Vector2f imageOffset = Vector2f(0, 0);
		Vector2f imageSize = Vector2f(0, 0);
		float labelHeight = 0;
		float height = 0;
		float bottomPadding = 0;

		static float ease(float t)
		{
			t -= 1;
			return Math::lerp(0, 1, t * t * t + 1);
		}

		Properties& getCurrentProperties(bool mixValues = true)
		{
			Properties& prop = mSelected ? mSelectedProperties : mDefaultProperties;

			if (mSelectedZoomPercent == 0.0f || mSelectedZoomPercent == 1.0f)
				if (!mSelected || (hasVideo && !isPlaying))
					return prop;

			if (mixValues)
			{
				mMixedProperties = prop;

				Properties* from = &mDefaultProperties;
				Properties* to = &mSelectedProperties;
				float pc = mSelectedZoomPercent;

				if (mSelected && hasVideo && isPlaying)
				{
					if (!isFading || !ALLOWANIMATIONS)
						return mVideoPlayingProperties;

					from = &mSelectedProperties;
					to = &mVideoPlayingProperties;
					pc = ease(fade);
				}

				mMixedProperties.Size = mixVectors(from->Size, to->Size, pc, 2);
				mMixedProperties.Padding = mixVectors(from->Padding, to->Padding, pc, 4);
				mMixedProperties.Label.mixProperties(from->Label, to->Label, pc);
				for (int i = 0; i < 5; ++i)
					mMixedProperties.Images[i].mixProperties(from->Images[i], to->Images[i], pc);

				return mMixedProperties;
			}
			else if (mSelected && hasVideo && isPlaying && !isFading)
				return mVideoPlayingProperties;

			return prop;
		}

		// resize, until the picture is placed
		void place(const Properties& currentProperties)
		{
			const Vector2f& size = currentProperties.Size;
			mSize = size;

			height = (int)(size.y() * currentProperties.Label.size.y());
			labelHeight = height;
			if (!currentProperties.Label.Visible || mLabelMerged || currentProperties.Label.size.x() == 0)
				height = 0;

			const float topPadding = currentProperties.Padding.y();
			bottomPadding = std::max(currentProperties.Padding.w(), height);

			imageOffset = Vector2f(currentProperties.Padding.x(), currentProperties.Padding.y());
			imageSize = Vector2f(size.x() - currentProperties.Padding.x() - currentProperties.Padding.z(), size.y() - topPadding - bottomPadding);
			if (mIsDefaultImage && currentProperties.Images[0].Loaded)
			{
				imageOffset.x() += imageSize.x() * 0.05;
				imageSize.x() *= 0.90;
			}
		}

		// picture: the middle of the picture, then its size
		bool label(const Properties& currentProperties, const float* picture, float* out) const
		{
			const auto set = [out](float x, float y, float w, float h)
			{
				out[0] = x;
				out[1] = y;
				out[2] = w;
				out[3] = h;
			};
			const auto& Label = currentProperties.Label;
			if (Label.Visible)
			{
				auto szRef = mLabelMerged ? mSize - imageOffset : mSize;
				set(Label.pos.x() * szRef.x(), Label.pos.y() * szRef.y(), Label.size.x() * szRef.x(), Label.size.y() * szRef.y());
				if (Label.pos.x() < 0)
				{
					if (currentProperties.Padding.x() == 0 && !mLabelMerged)
						set(picture[0] - picture[2] / 2, picture[3], picture[2], labelHeight);
					else
						set(0, szRef.y() - labelHeight, currentProperties.Size.x(), labelHeight);
				}
			}
			else if (mIsDefaultImage)
				set(mSize.x() * 0.1, mSize.y() * 0.2, mSize.x() - mSize.x() * 0.2, mSize.y() - mSize.y() * 0.3);
			return Label.Visible || mIsDefaultImage;
		}

		void video(const Properties& currentProperties, float* out) const
		{
			const Vector2f& size = currentProperties.Size;
			const bool isSize = currentProperties.Images[0].sizeMode == "size";
			out[0] = isSize ? size.x() / 2.0f : imageOffset.x() + imageSize.x() / 2.0f;
			out[1] = isSize ? (size.y() - height) / 2.0f : imageOffset.y() + imageSize.y() / 2.0f;
			out[2] = imageSize.x();
			out[3] = isSize ? size.y() - currentProperties.Padding.y() - bottomPadding : imageSize.y();
		}

		int background(const Properties& currentProperties, bool hasImage, float* out) const
		{
			const Vector2f& size = currentProperties.Size;
			float bkPosition[2] = { 0, 0 };
			float bkSize[2] = { size.x(), size.y() };
			if (hasImage && currentProperties.SelectionMode == "image")
			{
				if (currentProperties.Images[0].sizeMode == "minSize")
				{
					if (!mLabelMerged && currentProperties.Label.Visible)
						bkSize[1] = size.y() - bottomPadding + currentProperties.Padding.y();
				}
				else
				{
					for (int i = 0; i < 2; ++i)
					{
						bkPosition[i] = imageOffset[i] - mSelectedProperties.Padding[i];
						bkSize[i] = imageSize[i] + 2 * mSelectedProperties.Padding[i];
					}
				}
			}
			if (mSelectedZoomPercent != 1.0f && mAnimPosition.x() != 0 && mAnimPosition.y() != 0 && mSelected)
			{
				for (int i = 0; i < 2; ++i)
				{
					float x = mPosition[i] + bkPosition[i];
					x = mAnimPosition[i] * (1.0 - mSelectedZoomPercent) + x * mSelectedZoomPercent;
					bkPosition[i] = x - mPosition[i];
				}
			}
			std::copy_n(bkPosition, 2, out);
			std::copy_n(bkSize, 2, out + 2);

			if (mSelected && mAnimPosition == Vector2f(0, 0) && mSelectedZoomPercent != 1.0)
				return (unsigned char)(mSelectedZoomPercent * 255);
			return 255;
		}

		// renderContent: the part of the screen where the picture is drawn
		bool cut(const Properties& currentProperties, const Vector2f& at, float* out) const
		{
			if (mIsDefaultImage || currentProperties.Images[0].sizeMode != "minSize")
				return false;

			float padding = currentProperties.Padding.x();
			float topPadding = currentProperties.Padding.y();
			float bottom = topPadding;
			if (currentProperties.Label.Visible && !mLabelMerged)
				bottom = std::max((int)topPadding, (int)(mSize.y() * currentProperties.Label.size.y()));

			out[0] = (int)Math::round(at.x() + padding);
			out[1] = (int)Math::round(at.y() + topPadding);
			out[2] = (int)Math::round(mSize.x() - 2 * padding);
			out[3] = (int)Math::round(mSize.y() - topPadding - bottom);
			return true;
		}
	};
}   // namespace OldTile
