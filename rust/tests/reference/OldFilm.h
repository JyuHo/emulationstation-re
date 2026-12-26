#pragma once

// The picture of a video before Rust, with the drawing written down: what VideoVlcRender.cpp and VideoVlcVertex.cpp
// did. The size and the corners are those of OldImage.h, the effects those of OldVideo.h. Only for the tests.

#include "math/Transform4x4f.h"

#include "ComponentState.h"
#include "OldImage.h"
#include "OldVideo.h"
#include "WidgetRecorder.h"

namespace OldFilm
{
	struct Film : OldImage::Video
	{
		ComponentState place;   // only for its transform
		float mSaturation = 1.0f;
		int mEffect = 1;
		bool hasEffect = false;
		bool hasOwnOpacity = false;
		bool mHasStencil = false;

		// As the one of the pictures: the class of the videos had a copy of it
		Vector2f getSize() const
		{
			OldImage::Image image;
			static_cast<OldImage::State&>(image) = *this;
			return image.getSize();
		}

		void updateStencil(bool isInShader)
		{
			mHasStencil = mRoundCorners > 0 && !isInShader;
			if (mHasStencil)
				updateRoundCorners();
		}

		Transform4x4f getTransform()
		{
			std::copy_n(&mOrigin.x(), 2, place->place.origin);
			std::copy_n(&mSize.x(), 2, place->place.size);
			const Vector2f turned = getSize();
			place->isMoved = true;
			es_component_update_transform(place.get(), &turned.x());
			return place.at<Transform4x4f>(place->transform);
		}

		void updateFilmColors()
		{
			updateColors();
			if (!hasOwnOpacity)
				return;

			const float opacity = (mOpacity / 255.0f);
			for (auto& vertex : mVertices)
				vertex.col = ((mColorShift & 0xFFFFFF00u) | (unsigned char)((mColorShift & 0xFFu) * opacity));
		}

		bool isSeen(const WidgetRecorder& screen) const
		{
			float t = mFadeIn;
			if (mFadeIn < 1.0)
			{
				t = 1.0 - mFadeIn;
				t -= 1;   // cubic ease in
				t = Math::lerp(0, 1, t * t * t + 1);
				t = 1.0 - t;
			}
			if (t == 0.0)
				return false;

			return place->place.rotation != 0 || mTargetIsMin || screen.isOnScreen;
		}

		std::vector<Drawing> render(const Transform4x4f& parentTrans, const WidgetRecorder& screen, Transform4x4f& trans)
		{
			trans = parentTrans * getTransform();
			updateFilmColors();

			const float effectScale = hasEffect ? OldVideo::effectScale(mEffect, mFadeIn) : 1.0f;
			if (effectScale != 1.0f)
			{
				auto scale = place->place.scale;
				place->place.scale = scale * effectScale;
				trans = parentTrans * getTransform();
				place->place.scale = scale;
			}

			if (!screen.hasTexture)
				return {};

			Drawing picture = { 'i', { mSaturation }, { mHasStencil, true } };
			if (mHasStencil)
			{
				picture.numbers.push_back(0.0f);
				picture.numbers.insert(picture.numbers.end(), mRound, mRound + 5);
			}
			else
				picture.numbers.push_back(mRoundCorners < 1 ? Math::max(mSize.x(), mSize.y()) * mRoundCorners : mRoundCorners);

			for (const auto& vertex : mVertices)
			{
				picture.numbers.insert(picture.numbers.end(), { vertex.pos.x(), vertex.pos.y(), vertex.tex.x(), vertex.tex.y() });
				picture.colors.push_back(vertex.col);
			}
			return { { 'm', { trans.r3().x(), trans.r3().y() }, {} }, { '(', {}, {} }, picture, { ')', {}, {} } };
		}
	};
}   // namespace OldFilm
