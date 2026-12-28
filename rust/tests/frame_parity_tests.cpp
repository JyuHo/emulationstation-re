// Compares the frames of the windows and the buttons, that are written in Rust, with the C++ class they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldFrame.h"

#include "utils/RustText.h"
#include "ComponentState.h"
#include "TestTextures.h"

#include <algorithm>
#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	// Whole numbers are the same in any order of the sums
	float pixels(int limit)
	{
		return static_cast<float>(below(limit)) / 2.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void setProperty(EsComponent* now, const std::string& name, const EsWidgetProperty& value, bool isFromTheme)
	{
		const bool isSet = es_widget_set_property(now, Utils::RustText::view(name), &value, isFromTheme);
		check(isSet, "set " + name);
	}

	EsWidgetProperty color(unsigned int value)
	{
		return { ES_WIDGET_COLOR, false, value, {}, {} };
	}

	void checkProperties(const OldFrame::Frame& old, const EsComponent* now)
	{
		const std::pair<const char*, unsigned int> COLORS[] = { { "color", old.mCenterColor }, { "centerColor", old.mCenterColor }, { "edgeColor", old.mEdgeColor }, { "animateColor", old.mAnimateColor } };
		for (const auto& [name, expected] : COLORS)
			es_widget_property(now, Utils::RustText::view(std::string(name)), const_cast<unsigned int*>(&expected), [](void* out, const EsWidgetProperty* property)
			    { check(property->kind == ES_WIDGET_COLOR && property->color == *static_cast<unsigned int*>(out), "get a color"); });
	}

	void changeColors(OldFrame::Frame& old, EsComponent* now)
	{
		const unsigned int value = generator();
		const bool isFromTheme = below(2) == 0;
		switch (below(6))
		{
		case 0:
			old.mEdgeColor = old.mCenterColor = value;
			return setProperty(now, "color", color(value), isFromTheme);
		case 1:
			old.mCenterColor = value;
			return below(2) == 0 ? setProperty(now, "centerColor", color(value), isFromTheme) : es_frame_set_center(now, value);
		case 2:
			old.mEdgeColor = value;
			return below(2) == 0 ? setProperty(now, "edgeColor", color(value), isFromTheme) : es_frame_set_edge(now, value);
		case 3:
			old.mAnimateColor = value;
			return below(2) == 0 ? setProperty(now, "animateColor", color(value), isFromTheme) : es_frame_animate(now, value);
		case 4:
			old.mAnimateTiming = below(3) == 0 ? 0.0f : 1.0f + pixels(6000);
			if (below(2) == 0)
				return es_frame_set_time(now, old.mAnimateTiming);
			return setProperty(now, "animateColorTime", { ES_WIDGET_NUMBER, false, 0, { old.mAnimateTiming }, {} }, true);
		default:
			old.mOpacity = now->place.opacity = static_cast<unsigned char>(below(256));
		}
	}

	void changeCorner(OldFrame::Frame& old, EsComponent* now)
	{
		static const float KNOWN[] = { 0.0f, 0.02f, 0.5f, 1.0f, 2.0f, 16.0f };
		const float corner = KNOWN[below(6)];
		old.mCornerSize = below(4) == 0 ? Vector2f(pixels(80), pixels(80)) : Vector2f(corner, corner);
		if (below(2) == 0)
			es_frame_set_corner(now, &old.mCornerSize.x());
		else
			setProperty(now, "cornerSize", { ES_WIDGET_PAIR, false, 0, { old.mCornerSize.x(), old.mCornerSize.y() }, {} }, false);
	}

	void changePlace(OldFrame::Frame& old, EsComponent* now)
	{
		old.mOrigin = Vector2f(static_cast<float>(below(3)) / 2.0f, static_cast<float>(below(3)) / 2.0f);
		old.mPadding = below(3) == 0 ? Vector4f::Zero() : Vector4f(pixels(60), pixels(60), pixels(60), pixels(60));
		old.mVisible = below(8) != 0;
		old.mRotation = below(6) == 0 && old.mOrigin == Vector2f::Zero() ? 1.5f : 0.0f;
		std::copy_n(&old.mOrigin.x(), 2, now->place.origin);
		std::copy_n(&old.mOrigin.x(), 2, now->place.rotationOrigin);
		std::copy_n(&old.mPadding.x(), 4, now->place.padding);
		now->place.isVisible = old.mVisible;
		now->place.rotation = old.mRotation;

		const Vector2f size(pixels(3000), pixels(2000));
		const Vector3f position(pixels(900), pixels(900), 0.0f);
		const Vector2f more(pixels(80) - 32.0f, pixels(80) - 32.0f);
		old.fitTo(size, position, more);
		float area[4];
		es_frame_around(now, &size.x(), &position.x(), &more.x(), area);
		check(old.mPosition == Vector2f(area[0], area[1]) && old.mSize == Vector2f(area[2], area[3]), "around something");
		// The place is rounded so that both add the numbers without an error
		old.mPosition = Vector2f(Math::round(area[0]), Math::round(area[1]));
		old.mSize = Vector2f(2.0f * Math::round(area[2] / 2.0f), 2.0f * Math::round(area[3] / 2.0f));
		std::copy_n(&old.mPosition.x(), 2, now->place.position);
		std::copy_n(&old.mSize.x(), 2, now->place.size);
		now->isMoved = true;
	}

	// One of a theme can be read later: until then, the size of the last one is kept
	struct Picture
	{
		explicit Picture(const TestTextures& textures) :
		    all(textures) {}
		Picture(const Picture&) = delete;
		Picture& operator=(const Picture&) = delete;
		~Picture()
		{
			if (texture != nullptr)
				es_texture_close(texture);
		}

		void change(OldFrame::Frame& old, EsComponent* now)
		{
			if (texture != nullptr)
				es_texture_close(texture);
			texture = TestTextures::open(all.now, TestTextures::path(below(TestTextures::SIZES), false), false);
			isRead = below(4) != 0;
			if (!isRead)
				es_texture_unload(texture);
			old.mIsDefaultPicture = below(2) == 0;
			check(es_frame_set_picture(now, texture, old.mIsDefaultPicture) == isRead, "whether the picture is there");
			if (isRead)
				know(old);
		}

		void read(OldFrame::Frame& old, EsComponent* now)
		{
			const bool isNew = texture != nullptr && !isRead && below(2) == 0;
			if (isNew)
			{
				es_texture_ask(texture);
				isRead = true;
				know(old);
			}
			check(es_frame_arrive(now) == isNew, "the arrival of the picture");
			check(es_frame_has_size(now) == old.mHasTexture, "the size of the picture");
		}

		void know(OldFrame::Frame& old) const
		{
			const EsPixels size = es_texture_size(texture);
			old.mHasTexture = true;
			old.mTexture = Vector2f(static_cast<float>(size.width), static_cast<float>(size.height));
		}

		const TestTextures& all;
		EsTexture* texture = nullptr;
		bool isRead = false;
	};

	void frames(const TestTextures& textures)
	{
		Picture picture(textures);
		OldFrame::Frame old = {};
		old.mEdgeColor = generator();
		old.mCenterColor = generator();
		ComponentState now;
		es_frame_init(now.get(), old.mEdgeColor, old.mCenterColor);
		for (int i = 0; i < 25; ++i)
		{
			switch (i < 4 ? i : below(6))
			{
			case 0:
				picture.change(old, now.get());
				break;
			case 1:
				changePlace(old, now.get());
				break;
			case 2:
				changeColors(old, now.get());
				break;
			case 3:
				changeCorner(old, now.get());
				break;
			default:
			{
				const int elapsed = below(3000);
				old.update(elapsed);
				es_widget_update(now.get(), elapsed);
			}
			}

			picture.read(old, now.get());
			uint32_t colors[2];
			es_frame_colors(now.get(), colors);
			check(colors[0] == old.mEdgeColor && colors[1] == old.mCenterColor, "colors");
			Vector2f corner;
			es_frame_corner(now.get(), &corner.x());
			check(corner == old.mCornerSize, "corner");
			check(es_frame_is_animated(now.get()) == (old.mAnimateTiming > 0), "animated");

			WidgetRecorder recorder;
			recorder.isOnScreen = below(8) != 0;
			recorder.hasTexture = below(8) != 0;
			const Vector2f parent(static_cast<float>(below(200)), static_cast<float>(below(200)));
			recorder.render(now.get(), parent.x(), parent.y());
			check(old.render(parent, recorder) == recorder.drawings, "drawing of a frame");
			// A picture that is not there yet is asked again, so that it is loaded
			check(old.mHasTexture || recorder.bindings == (old.mVisible && picture.texture != nullptr ? 1 : 0), "loading of the picture");
			checkProperties(old, now.get());
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 20000; ++i)
		frames(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
