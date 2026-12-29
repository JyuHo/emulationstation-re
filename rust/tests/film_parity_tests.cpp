// Compares the picture of the videos, that is written in Rust, with the C++ class it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldFilm.h"

#include "utils/RustText.h"
#include "TestTextures.h"
#include "es_rust_film.h"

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

	float length()
	{
		static const float KNOWN[] = { 0.0f, 100.0f, 33.0f, 1280.0f };
		return below(3) == 0 ? KNOWN[below(4)] : static_cast<float>(below(200000)) / 97.0f;
	}

	float part()
	{
		return static_cast<float>(below(5)) / 4.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	bool same(const float* old, const float* now, size_t count)
	{
		return std::equal(old, old + count, now, [](float a, float b)
		    { return a == b || (std::isnan(a) && std::isnan(b)); });
	}

	bool same(const std::vector<Drawing>& old, const std::vector<Drawing>& now)
	{
		return std::equal(old.begin(), old.end(), now.begin(), now.end(), [](const Drawing& a, const Drawing& b)
		    { return a.kind == b.kind && a.colors == b.colors && a.numbers.size() == b.numbers.size() && same(a.numbers.data(), b.numbers.data(), a.numbers.size()); });
	}

	struct Pair
	{
		OldFilm::Film old;
		OldImage::Texture texture;
		const EsTexture* const picture;
		ComponentState now;
		EsFilmOptions* options = es_film_init(now.get());

		explicit Pair(const EsTexture* shown) :
		    picture(shown)
		{
			old.mBottomRightCrop = Vector2f(1.0f, 1.0f);
			old.mFadeIn = 0.0f;
		}

		void set(const std::string& name, const EsWidgetProperty& value, bool isFromTheme)
		{
			check(es_widget_set_property(now.get(), Utils::RustText::view(name), &value, isFromTheme), "set " + name);
		}

		void updateCut()
		{
			const bool isInShader = below(3) == 0;
			old.updateStencil(isInShader);
			es_film_update_cut(now.get(), isInShader);
		}

		void updateVertices()
		{
			if (old.mTexture == nullptr)
				return;

			const float size[2] = { static_cast<float>(texture.size.x()), static_cast<float>(texture.size.y()) };
			old.updateVertices();
			es_film_update_corners(now.get(), size);
			updateCut();
		}

		void resize()
		{
			if (old.mTexture == nullptr)
				return;

			const float video[2] = { static_cast<float>(old.mVideoWidth), static_cast<float>(old.mVideoHeight) };
			old.resize();
			es_film_resize(now.get(), video);
			updateVertices();
		}

		void changeTexture()
		{
			texture.size = Vector2i(1 + below(3000), 1 + below(3000));
			old.mVideoWidth = texture.size.x();
			old.mVideoHeight = texture.size.y();
			old.mTexture = below(6) != 0 ? &texture : nullptr;
			es_film_set_texture(now.get(), old.mTexture != nullptr ? picture : nullptr);
			resize();
		}

		void changeTarget()
		{
			old.mTargetSize = Vector2f(length(), length());
			std::copy_n(&old.mTargetSize.x(), 2, options->target);
			changePadding();
			old.mSize = old.mTargetSize;
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			const int kind = below(3);
			old.mTargetIsMax = options->isMax = kind == 1;
			old.mTargetIsMin = options->isMin = kind == 2;
			resize();
		}

		// Less than the target, or else the old code cut more than the whole picture
		void changePadding()
		{
			const Vector2f target = old.mTargetSize;
			old.mPadding = below(2) == 0 ? Vector4f::Zero() : Vector4f(target.x() * part() / 2.0f, target.y() * part() / 2.0f, target.x() * part() / 2.1f, target.y() * part() / 2.1f);
			std::copy_n(&old.mPadding.x(), 4, now->place.padding);
		}

		void changePlace()
		{
			old.mOrigin = Vector2f(part(), part());
			changePadding();
			std::copy_n(&old.mOrigin.x(), 2, now->place.origin);
			auto& place = now->place;
			place.position[0] = length();
			place.position[1] = length();
			place.rotation = below(5) == 0 ? 1.5f : 0.0f;
			place.scale = below(2) == 0 ? 1.0f : part() * 2.0f;
			place.scaleOrigin[0] = part();
			place.rotationOrigin[1] = part();
			old.place->place = place;
			resize();
		}

		void changeColors()
		{
			old.mColorShift = below(6) == 0 ? 0 : generator();
			set("color", { ES_WIDGET_COLOR, false, old.mColorShift, {}, {} }, below(2) == 0);
			old.mOpacity = now->place.opacity = static_cast<unsigned char>(below(3) == 0 ? 0 : below(256));
			old.mSaturation = part();
			set("saturation", { ES_WIDGET_NUMBER, false, 0, { old.mSaturation }, {} }, false);
		}

		void changeLook()
		{
			static const std::string EFFECTS[] = { "none", "bump", "size", "slideRight", "other" };
			const int effect = below(5);
			old.mEffect = effect % 4;
			const EsWidgetProperty name = { ES_WIDGET_TEXT, false, 0, {}, Utils::RustText::view(EFFECTS[effect]) };
			es_widget_set_property(now.get(), Utils::RustText::view(std::string("effect")), &name, true);
			check(options->effect == old.mEffect, "effect");
			old.hasEffect = options->hasEffect = below(3) != 0;
			old.hasOwnOpacity = options->hasOwnOpacity = below(4) == 0;
			old.mRoundCorners = options->roundCorners = below(3) == 0 ? 0.0f : part() * (below(2) == 0 ? 1.0f : 40.0f);
			updateCut();
		}

		void checkProperties()
		{
			const std::pair<std::string, EsWidgetProperty> PROPERTIES[] = {
				{ "color", { ES_WIDGET_COLOR, false, old.mColorShift, {}, {} } },
				{ "roundCorners", { ES_WIDGET_NUMBER, false, 0, { old.mRoundCorners }, {} } },
				{ "saturation", { ES_WIDGET_NUMBER, false, 0, { old.mSaturation }, {} } },
			};
			for (const auto& [name, expected] : PROPERTIES)
			{
				EsWidgetProperty found = {};
				es_widget_property(now.get(), Utils::RustText::view(name), &found, [](void* out, const EsWidgetProperty* property)
				    { *static_cast<EsWidgetProperty*>(out) = *property; });
				check(found.kind == expected.kind && found.color == expected.color && found.numbers[0] == expected.numbers[0], "get " + name);
			}

			const Vector2f size = old.getSize();
			Vector2f shown;
			es_film_shown_size(now.get(), &shown.x());
			check(same(&size.x(), &shown.x(), 2), "size");
		}

		void draw()
		{
			old.mFadeIn = options->playback.fade = below(4) == 0 ? static_cast<float>(below(2)) : static_cast<float>(below(1000)) / 999.0f;
			WidgetRecorder recorder;
			recorder.isOnScreen = below(3) != 0;
			recorder.hasTexture = below(8) != 0 && old.mTexture != nullptr;

			Transform4x4f parent = Transform4x4f::Identity();
			parent.translate(static_cast<float>(below(200)), static_cast<float>(below(200)));
			const EsWidgetCanvas canvas = recorder.canvas();
			check(old.isSeen(recorder) == es_film_is_seen(now.get(), &parent.r0().x(), &canvas), "seen");

			Vector2f turned;
			es_film_shown_size(now.get(), &turned.x());
			now->isMoved = true;
			es_component_update_transform(now.get(), &turned.x());
			const bool isDrawn = es_film_draw(now.get(), &parent.r0().x(), &canvas);
			Transform4x4f place;
			check(same(old.render(parent, recorder, place), recorder.drawings), "drawing of a video");
			check(isDrawn == recorder.hasTexture && (!isDrawn || same(&place.r0().x(), recorder.matrix, 16)), "place of a video");
		}
	};

	void videos(const EsTexture* picture)
	{
		Pair pair(picture);
		for (int i = 0; i < 40; ++i)
		{
			switch (i < 5 ? i : below(9))
			{
			case 0:
				pair.changeTexture();
				break;
			case 1:
				pair.changeTarget();
				break;
			case 2:
				pair.changePlace();
				break;
			case 3:
				pair.changeColors();
				break;
			case 4:
				pair.changeLook();
				break;
			default:
				break;   // only draws it again
			}
			pair.checkProperties();
			pair.draw();
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	const TestTexture picture(textures, 0, false, false);
	for (int i = 0; i < 20000; ++i)
		videos(picture.now);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
