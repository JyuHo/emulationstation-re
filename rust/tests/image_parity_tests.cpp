// Compares how the pictures and the videos fill their place in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldImage.h"

#include "es_rust.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	float length()
	{
		static const float KNOWN[] = { 0.0f, 100.0f, 33.0f, 1280.0f };
		return below(3) == 0 ? KNOWN[below(4)] : static_cast<float>(below(200000)) / 97.0f;
	}

	float part()
	{
		return below(3) == 0 ? static_cast<float>(below(3)) / 2.0f : static_cast<float>(below(1001)) / 1000.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// 0 and -0 are the same, and what is not a number too
	void check(const float* old, const float* now, size_t count, const std::string& what)
	{
		for (size_t i = 0; i < count; ++i)
			check(old[i] == now[i] || (std::isnan(old[i]) && std::isnan(now[i])), what + " " + std::to_string(i) + ": " + std::to_string(old[i]) + " " + std::to_string(now[i]));
	}

	EsImage toRust(const OldImage::State& s, bool isVideo)
	{
		return { { s.mSize.x(), s.mSize.y() }, { s.mTargetSize.x(), s.mTargetSize.y() }, { s.mPadding.x(), s.mPadding.y(), s.mPadding.z(), s.mPadding.w() },
			{ s.mOrigin.x(), s.mOrigin.y() }, { s.mTopLeftCrop.x(), s.mTopLeftCrop.y() }, { s.mBottomRightCrop.x(), s.mBottomRightCrop.y() },
			s.mTargetIsMax, s.mTargetIsMin, s.mTexture->tiled, s.mTexture->scalable, s.mFlipX, s.mFlipY, isVideo };
	}

	void fill(OldImage::State& s, OldImage::Texture& texture, bool isVideo)
	{
		s.mTexture = &texture;
		texture.size = Vector2i(1 + static_cast<int>(below(3000)), 1 + static_cast<int>(below(3000)));
		texture.physical = below(2) == 0 ? Vector2f(length() + 1.0f, length() + 1.0f) : Vector2f(static_cast<float>(texture.size.x()), static_cast<float>(texture.size.y()));
		texture.tiled = !isVideo && below(5) == 0;
		texture.scalable = !isVideo && below(3) == 0;
		if (isVideo)
		{
			s.mVideoWidth = texture.size.x();
			s.mVideoHeight = texture.size.y();
			texture.physical = Vector2f(static_cast<float>(s.mVideoWidth), static_cast<float>(s.mVideoHeight));
		}
		s.mSize = Vector2f(length(), length());
		s.mTargetSize = Vector2f(length(), length());
		s.mOrigin = Vector2f(part(), part());
		s.mBottomRightCrop = Vector2f(1.0f, 1.0f);
		if (below(2) == 0)
			// Not larger than the target of a video: its old cut was wrong then
			s.mPadding = Vector4f(s.mTargetSize.x() * part() / 2.0f, s.mTargetSize.y() * part() / 2.0f, s.mTargetSize.x() * part() / 2.1f, s.mTargetSize.y() * part() / 2.1f);
		if (!isVideo && below(5) == 0)
			s.mPadding = Vector4f(length(), length(), length(), length());
		s.mTargetIsMax = below(3) == 0;
		s.mTargetIsMin = below(3) == 0;
		s.mFlipX = !isVideo && below(3) == 0;
		s.mFlipY = !isVideo && below(3) == 0;
		s.mColorShift = static_cast<unsigned int>(generator());
		s.mColorShiftEnd = static_cast<unsigned int>(generator());
		s.mColorGradientHorizontal = below(2) == 0;
		s.mOpacity = static_cast<unsigned char>(below(256));
		s.mFadeOpacity = static_cast<unsigned char>(below(256));
		s.mFading = below(2) == 0;
		s.mFadeIn = static_cast<float>(below(1101)) / 1000.0f;
		s.mRoundCorners = part() * (below(2) == 0 ? 1.0f : 40.0f);
	}

	void same(const OldImage::State& old, const EsImage& now, const std::string& what)
	{
		check(&old.mSize.x(), now.size, 2, what + " size");
		check(&old.mTopLeftCrop.x(), now.cropStart, 2, what + " crop start");
		check(&old.mBottomRightCrop.x(), now.cropEnd, 2, what + " crop end");
	}

	template <typename T>
	void corners(T& old, const EsImage& now, const std::string& what)
	{
		const float texture[2] = { static_cast<float>(old.mTexture->size.x()), static_cast<float>(old.mTexture->size.y()) };
		EsImageCorner found[4];
		es_image_corners(&now, texture, found);
		old.updateVertices();
		for (int i = 0; i < 4; ++i)
		{
			check(&old.mVertices[i].pos.x(), found[i].place, 2, what + " place of corner " + std::to_string(i));
			check(&old.mVertices[i].tex.x(), found[i].texture, 2, what + " texture of corner " + std::to_string(i));
		}
	}

	void rounded(const OldImage::State& old, const EsImage& now, const std::string& what)
	{
		if (old.mRoundCorners <= 0)
			return;
		float place[5];
		es_image_rounded(&now, place);
		place[4] = es_image_radius(old.mRoundCorners, place[2], place[3]);
		check(old.mRound, place, 5, what + " round corners");
	}

	void pictures()
	{
		OldImage::Texture texture;
		OldImage::Image old;
		fill(old, texture, false);
		EsImage now = toRust(old, false);
		if (below(4) != 0)
		{
			old.resize();
			es_image_resize(&now, &texture.physical.x());
		}
		same(old, now, "picture");
		corners(old, now, "picture");

		const Vector2f size = old.getSize();
		float shown[2];
		es_image_shown_size(&now, shown);
		check(&size.x(), shown, 2, "size of the picture");

		OldImage::Renderer::screen = below(2) == 0 ? Vector2f(1280.0f, 720.0f) : Vector2f(320.0f, 240.0f);
		const OldImage::MaxSizeInfo info = old.getMaxSizeInfo();
		EsPictureLimit limit = {};
		const bool isLimited = es_image_loaded_size(&now, &OldImage::Renderer::screen.x(), &limit);
		check(isLimited != info.isEmpty, "loaded size");
		if (isLimited && !info.isEmpty)
			check(info.size.x() == limit.width && info.size.y() == limit.height && info.covers == limit.covers, "loaded size: " + std::to_string(info.size.x()) + " " + std::to_string(limit.width));

		old.updateRoundCorners();
		rounded(old, now, "picture");

		old.updateColors();
		const float opacity = es_image_opacity(old.mOpacity, old.mFading ? old.mFadeOpacity : 255);
		check(old.mVertices[0].col == es_color_fade(old.mColorShift, opacity) && old.mVertices[3].col == es_color_fade(old.mColorShiftEnd, opacity), "colors");
	}

	// What render() did
	void drawing()
	{
		OldImage::Texture texture;
		OldImage::Image old;
		fill(old, texture, false);
		const EsImage now = toRust(old, false);

		const int horizontal = static_cast<int>(below(3)) - 1;
		const int vertical = static_cast<int>(below(3)) - 1;
		Vector2f targetSizePos = (old.mTargetSize - old.mSize) * old.mOrigin * -1;
		float expected[2][2] = {};
		if (vertical < 0)
			expected[0][1] = targetSizePos.y();
		else if (vertical > 0)
		{
			expected[0][0] = targetSizePos.x();
			expected[0][1] = targetSizePos.y() + old.mTargetSize.y() - old.mSize.y();
		}
		if (horizontal < 0)
			expected[1][0] = targetSizePos.x();
		else if (horizontal > 0)
		{
			expected[1][0] = targetSizePos.x() + old.mTargetSize.x() - old.mSize.x();
			expected[1][1] = targetSizePos.y();
		}
		float moves[2][2];
		es_image_alignment(&now, static_cast<int8_t>(horizontal), static_cast<int8_t>(vertical), moves);
		check(expected[0], moves[0], 4, "alignment");

		const Vector2f mReflection(part(), part());
		float baseOpacity = (old.mOpacity * (old.mFading ? old.mFadeOpacity / 255.0 : 1.0)) / 255.0;
		float alpha = baseOpacity * ((old.mColorShift & 0x000000ffu)) / 255.0;
		float alpha2 = baseOpacity * alpha * mReflection.y();
		alpha *= mReflection.x();
		const unsigned int top = (old.mColorShift & 0xffffff00) + (unsigned char)(255.0 * alpha);
		const unsigned int bottom = (old.mColorShift & 0xffffff00) + (unsigned char)(255.0 * alpha2);
		uint32_t colors[2];
		es_image_reflection(old.mColorShift, es_image_opacity(old.mOpacity, old.mFading ? old.mFadeOpacity : 255), &mReflection.x(), colors);
		check(top == colors[0] && bottom == colors[1], "reflection");
	}

	void videos()
	{
		OldImage::Texture texture;
		OldImage::Video old;
		fill(old, texture, true);
		EsImage now = toRust(old, true);
		if (below(4) != 0)
		{
			old.resize();
			es_image_resize(&now, &texture.physical.x());
		}
		same(old, now, "video");
		corners(old, now, "video");

		old.updateColors();
		const float opacity = (old.mOpacity / 255.0f) * es_video_opacity(old.mFadeIn);
		check(old.mVertices[0].col == es_color_fade(old.mColorShift, opacity), "color of the video");

		old.updateRoundCorners();
		std::fill(std::begin(now.padding), std::end(now.padding), 0.0f);
		rounded(old, now, "video");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
	{
		pictures();
		drawing();
		videos();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
