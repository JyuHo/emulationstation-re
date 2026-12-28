// Compares the pictures of the themes and the menus, that are written in Rust, with the C++ class they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldPicture.h"

#include "utils/RustText.h"
#include "ComponentState.h"
#include "TestTextures.h"
#include "es_rust_picture.h"

#include <cstdio>
#include <memory>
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

	bool same(const std::vector<Drawing>& old, const std::vector<Drawing>& now)
	{
		if (old.size() != now.size())
			return false;

		for (size_t i = 0; i < old.size(); ++i)
		{
			const auto isSame = [](float a, float b)
			{ return a == b || (std::isnan(a) && std::isnan(b)); };
			if (old[i].kind != now[i].kind || old[i].colors != now[i].colors || !std::equal(old[i].numbers.begin(), old[i].numbers.end(), now[i].numbers.begin(), now[i].numbers.end(), isSame))
				return false;
		}
		return true;
	}

	EsWidgetProperty color(unsigned int value)
	{
		return { ES_WIDGET_COLOR, false, value, {}, {} };
	}

	EsWidgetProperty numbers(EsWidgetPropertyKind kind, float a, float b = 0.0f)
	{
		return { kind, false, 0, { a, b }, {} };
	}

	EsWidgetProperty yes(bool value)
	{
		return { ES_WIDGET_BOOL, value, 0, {}, {} };
	}

	EsWidgetProperty text(const std::string& value)
	{
		return { ES_WIDGET_TEXT, false, 0, {}, Utils::RustText::view(value) };
	}

	struct Pair
	{
		OldPicture::Picture old;
		OldImage::Texture texture;
		ComponentState now;
		EsPictureOptions* options = es_picture_init(now.get(), false);

		const TestTextures& textures;
		std::unique_ptr<TestTexture> picture;

		explicit Pair(const TestTextures& all) :
		    textures(all)
		{
			// As a new component
			old.mBottomRightCrop = Vector2f(1.0f, 1.0f);
			old.mColorGradientHorizontal = true;
			old.mFading = false;
			old.updateColors();
		}

		void set(const std::string& name, const EsWidgetProperty& value, bool isFromTheme)
		{
			check(es_widget_set_property(now.get(), Utils::RustText::view(name), &value, isFromTheme), "set " + name);
		}

		void updateVertices()
		{
			check(es_picture_update_corners(now.get()) == (old.mTexture != nullptr), "the corners need a picture");
			if (old.mTexture == nullptr)
				return;

			old.updateVertices();
			updateColors();
			updateCut();
		}

		void updateColors()
		{
			old.updateColors();
			es_picture_update_colors(now.get());
		}

		void updateCut()
		{
			const bool isInShader = below(3) == 0;
			old.updateStencil(isInShader);
			es_picture_update_cut(now.get(), isInShader);
		}

		void resize()
		{
			check(es_picture_resize(now.get()) == (old.mTexture != nullptr), "the size needs a picture");
			if (old.mTexture == nullptr)
				return;

			old.resize();
			es_texture_grow(picture->old, { static_cast<float>(Math::rasterSize(old.mSize.x())), static_cast<float>(Math::rasterSize(old.mSize.y())) });
			check(picture->isSame(), "the size of the picture");
			readSize();
			updateVertices();
		}

		void readSize()
		{
			const EsPixels size = es_texture_size(picture->old);
			const EsArea own = es_texture_own_size(picture->old);
			texture.size = Vector2i(size.width, size.height);
			texture.physical = Vector2f(own.width, own.height);
		}

		void changeTexture()
		{
			texture.tiled = below(5) == 0;
			texture.scalable = below(8) == 0;
			auto next = std::make_unique<TestTexture>(textures, below(TestTextures::SIZES), texture.scalable, texture.tiled);
			old.mTexture = below(6) != 0 ? &texture : nullptr;
			es_picture_replace(now.get(), old.mTexture != nullptr ? next->now : nullptr);
			picture = std::move(next);
			check(es_picture_has_texture(now.get()) == (old.mTexture != nullptr), "whether it has a picture");
			readSize();
			old.mForceLoad = options->isLoadedFirst = below(4) == 0;
			resize();
		}

		void changeTarget()
		{
			old.mTargetSize = Vector2f(length(), length());
			std::copy_n(&old.mTargetSize.x(), 2, options->target);
			old.mSize = old.mTargetSize;
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			const int kind = below(3);
			old.mTargetIsMax = options->isMax = kind == 1;
			old.mTargetIsMin = options->isMin = kind == 2;
			resize();
		}

		void changePlace()
		{
			old.mOrigin = Vector2f(part(), part());
			old.mPadding = below(2) == 0 ? Vector4f::Zero() : Vector4f(length() / 20.0f, length() / 20.0f, length() / 20.0f, length() / 20.0f);
			old.mVisible = below(8) != 0;
			old.mRotation = below(5) == 0 ? 1.5f : 0.0f;
			std::copy_n(&old.mOrigin.x(), 2, now->place.origin);
			std::copy_n(&old.mPadding.x(), 4, now->place.padding);
			now->place.position[0] = length();
			now->place.position[1] = length();
			now->place.rotation = old.mRotation;
			now->place.isVisible = old.mVisible;
			old.mCheckClipping = below(4) != 0;
			options->isAlwaysDrawn = !old.mCheckClipping;
			old.mFlipX = options->flipsX = below(3) == 0;
			old.mFlipY = options->flipsY = below(3) == 0;
			resize();
		}

		void changeColors()
		{
			const unsigned int value = below(6) == 0 ? 0 : generator();
			switch (below(5))
			{
			case 0:
				old.setColorShift(value);
				set("color", color(value), true);
				break;
			case 1:
				old.setColorProperty(value);
				set("color", color(value), false);
				break;
			case 2:
				old.mColorShiftEnd = value;
				set("colorEnd", color(value), below(2) == 0);
				break;
			case 3:
			{
				const std::string type = below(2) == 0 ? "horizontal" : "vertical";
				old.mColorGradientHorizontal = type.compare("horizontal");
				const EsWidgetProperty property = text(type);
				es_widget_set_property(now.get(), Utils::RustText::view(std::string("gradientType")), &property, true);
				break;
			}
			default:
				old.mOpacity = now->place.opacity = static_cast<unsigned char>(below(3) == 0 ? 0 : below(256));
			}
			updateColors();
		}

		void changeLook()
		{
			old.mReflection = Vector2f(part(), part());
			set("reflexion", numbers(ES_WIDGET_PAIR, old.mReflection.x(), old.mReflection.y()), false);
			set("reflexionOnFrame", yes(old.mReflectOnBorders = below(2) == 0), true);
			set("autoFade", yes(old.mAllowFading = below(4) != 0), below(2) == 0);
			set("shader.enabled", yes(old.mCustomShaderEnabled = below(2) == 0), false);
			old.mSaturation = part();
			set("saturation", numbers(ES_WIDGET_NUMBER, old.mSaturation), false);
			old.mRoundCorners = below(3) == 0 ? 0.0f : part() * (below(2) == 0 ? 1.0f : 40.0f);
			set("roundCorners", numbers(ES_WIDGET_NUMBER, old.mRoundCorners), false);
			updateCut();

			static const std::string HORIZONTAL[] = { "left", "center", "right" };
			static const std::string VERTICAL[] = { "top", "middle", "bottom" };
			old.mHorizontal = below(3) - 1;
			old.mVertical = below(3) - 1;
			set("horizontalAlignment", text(HORIZONTAL[old.mHorizontal + 1]), true);
			set("verticalAlignment", text(VERTICAL[old.mVertical + 1]), true);
		}

		void checkSizes()
		{
			const Vector2f size = old.getSize();
			Vector2f shown;
			es_picture_shown_size(now.get(), &shown.x());
			check(size == shown || std::isnan(size.x()) || std::isnan(size.y()), "size");

			OldImage::Renderer::screen = below(2) == 0 ? Vector2f(1280.0f, 720.0f) : Vector2f(320.0f, 240.0f);
			const OldImage::MaxSizeInfo info = old.getMaxSizeInfo();
			EsPictureLimit limit = {};
			const bool isLimited = es_picture_loaded_size(now.get(), &OldImage::Renderer::screen.x(), &limit);
			check(isLimited != info.isEmpty && (info.isEmpty || (info.size == Vector2f(limit.width, limit.height) && info.covers == limit.covers)), "loaded size");
		}

		void checkProperties()
		{
			const std::pair<std::string, EsWidgetProperty> PROPERTIES[] = {
				{ "color", color(old.mColorShift) },
				{ "colorEnd", color(old.mColorShiftEnd) },
				{ "reflexion", numbers(ES_WIDGET_PAIR, old.mReflection.x(), old.mReflection.y()) },
				{ "roundCorners", numbers(ES_WIDGET_NUMBER, old.mRoundCorners) },
				{ "saturation", numbers(ES_WIDGET_NUMBER, old.mSaturation) },
				{ "autoFade", yes(old.mAllowFading) },
				{ "shader.enabled", yes(old.mCustomShaderEnabled) },
			};
			for (const auto& [name, expected] : PROPERTIES)
			{
				EsWidgetProperty found = {};
				es_widget_property(now.get(), Utils::RustText::view(name), &found, [](void* out, const EsWidgetProperty* property)
				    { *static_cast<EsWidgetProperty*>(out) = *property; });
				check(found.kind == expected.kind && found.color == expected.color && found.isTrue == expected.isTrue && found.numbers[0] == expected.numbers[0] && found.numbers[1] == expected.numbers[1], "get " + name);
			}
		}

		void draw()
		{
			WidgetRecorder recorder;
			recorder.isOnScreen = below(8) != 0;
			recorder.hasTexture = below(3) != 0;
			now->isMoved = true;
			es_component_update_transform(now.get(), now->place.size);
			Transform4x4f parent = Transform4x4f::Identity();
			parent.translate(static_cast<float>(below(200)), static_cast<float>(below(200)));
			Transform4x4f own;
			std::copy_n(now->transform, 16, &own.r0().x());
			recorder.render(now.get(), parent.r3().x(), parent.r3().y());
			check(same(old.render(parent * own, recorder), recorder.drawings), "drawing of a picture");
		}
	};

	void pictures(const TestTextures& textures)
	{
		Pair pair(textures);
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
				break;   // only draws it again: it appears
			}
			pair.checkSizes();
			pair.checkProperties();
			pair.draw();
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 4000; ++i)
		pictures(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
