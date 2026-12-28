#pragma once

// SwitchComponent, SliderComponent and ButtonComponent before Rust, with what they used of ImageComponent,
// NinePatchComponent and Font, that already called Rust. Only for the tests.
//
// What was wrong and is not any more, here too:
// - the picture of a switch, and its side when the language is read from the right, always follow its state, and a value
//   that is not "auto" leaves the automatic choice;
// - the knob of a slider that is left to the emulator came back when its opacity changed;
// - the color of a frame had the opacity of the button when it was chosen, then once more when it was drawn.

#include "math/Transform4x4f.h"

#include "OldControls.h"
#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "es_rust_picture.h"
#include "utils/RustText.h"

#include <functional>

namespace OldMenuControls
{
	inline unsigned int applyColorOpacity(unsigned int color, unsigned char opacity)
	{
		const unsigned char alpha = color & 0xFF;
		return (color & 0xFFFFFF00) | ((alpha * opacity) / 255);
	}

	struct Component
	{
		Component() = default;
		Component(const Component&) = delete;
		Component& operator=(const Component&) = delete;
		virtual ~Component() = default;

		ComponentState mState;
		Vector2f& mSize = mState.at<Vector2f>(mState->place.size);

		unsigned char getOpacity() const
		{
			return es_component_seen_opacity(mState.get());
		}

		void setOpacity(unsigned char opacity)
		{
			mState->place.opacity = opacity;
			onOpacityChanged();
		}

		virtual void onOpacityChanged() {}

		void setPosition(float x, float y)
		{
			mState->place.position[0] = x;
			mState->place.position[1] = y;
			mState->isMoved = true;
		}

		void render(WidgetRecorder& recorder, const Vector2f& parent) const
		{
			const size_t start = recorder.drawings.size();
			recorder.render(mState.get(), parent.x(), parent.y());
			// The mark of the children: it has none
			std::erase_if(recorder.drawings, [&](const Drawing& drawing)
			    { return drawing.kind == 'c' && &drawing >= recorder.drawings.data() + start; });
		}
	};

	struct Image : Component
	{
		explicit Image(const EsTextures* textures) :
		    mTextures(textures) {}

		void updateVertices() const
		{
			if (!es_picture_update_corners(mState.get()))
				return;
			es_picture_update_colors(mState.get());
			es_picture_update_cut(mState.get(), false);
		}

		void resize()
		{
			mState->isMoved = true;
			if (es_picture_resize(mState.get()))
				updateVertices();
		}

		void setImage(const std::string& path)
		{
			if (!mPath.empty() && mPath == path)
				return;
			mPath = path;
			es_picture_leave(mState.get());

			EsTexture* texture = nullptr;
			if (!path.empty())
			{
				const float screen[2] = { 1280, 720 };
				EsPictureLimit limit = {};
				const bool isLimited = es_picture_loaded_size(mState.get(), screen, &limit);
				texture = es_texture_share(mTextures, Utils::RustText::view(path), {}, { false, false, true, false }, isLimited ? &limit : nullptr, true);
			}
			if (es_picture_show(mState.get(), texture, false))
			{
				resize();
				updateVertices();
				es_picture_update_colors(mState.get());
			}
			if (texture != nullptr)
				es_texture_close(texture);
			if (mPicture->target[0] != 0 || mPicture->target[1] != 0)
				resize();
		}

		void setResize(float width, float height)
		{
			if (mSize.x() != 0 && mSize.y() != 0 && mPicture->target[0] == width && mPicture->target[1] == height)
				return;
			mPicture->target[0] = width;
			mPicture->target[1] = height;
			mSize = Vector2f(width, height);
			resize();
		}

		void setSize(const Vector2f& size)
		{
			mSize = size;
			if (es_picture_has_texture(mState.get()))
			{
				mPicture->target[0] = size.x();
				mPicture->target[1] = size.y();
				resize();
			}
			mState->isMoved = true;
			updateVertices();
		}

		Vector2f getSize() const
		{
			Vector2f size;
			es_picture_shown_size(mState.get(), &size.x());
			return size;
		}

		void setColorShift(unsigned int color) const
		{
			mPicture->color = mPicture->colorEnd = color;
			es_picture_update_colors(mState.get());
		}

		void setFlipX(bool isFlipped) const
		{
			mPicture->flipsX = isFlipped;
			updateVertices();
		}

		void onOpacityChanged() override
		{
			es_picture_update_colors(mState.get());
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent)
		{
			if (es_picture_arrive(mState.get()))
			{
				resize();
				updateVertices();
				es_picture_update_colors(mState.get());
			}
			render(recorder, parent);
		}

		const EsTextures* const mTextures;
		EsPictureOptions* const mPicture = es_picture_init(mState.get(), false);
		std::string mPath;
	};

	struct Frame : Component
	{
		Frame(const EsTextures* textures, const std::string& path, const float* corner) :
		    mTextures(textures)
		{
			es_frame_init(mState.get(), 0xFFFFFFFF, 0xFFFFFFFF);
			es_frame_set_corner(mState.get(), corner);
			setImagePath(path);
		}

		void setImagePath(const std::string& path)
		{
			if (mPath == path)
				return;
			mPath = path;
			EsTexture* const texture = es_texture_share(mTextures, Utils::RustText::view(path), {}, { false, true, true, false }, nullptr, true);
			es_frame_set_picture(mState.get(), texture, path == ":/frame.png");
			es_texture_close(texture);
		}

		void setColor(unsigned int color) const
		{
			es_frame_set_edge(mState.get(), color);
			es_frame_set_center(mState.get(), color);
		}

		void fitTo(const Vector2f& size, const Vector2f& position)
		{
			float corner[2];
			es_frame_corner(mState.get(), corner);
			const float more[2] = { -corner[0] * 2, -corner[1] * 2 };
			float area[4];
			es_frame_around(mState.get(), &size.x(), &position.x(), more, area);
			mSize = Vector2f(area[2], area[3]);
			setPosition(area[0], area[1]);
		}

		const EsTextures* const mTextures;
		std::string mPath;
	};

	// Font::buildTextCache
	struct TextCache
	{
		TextCache(EsFont* font, const std::string& text, float x, float y, unsigned int color)
		{
			const EsTextStyle style = { { x, y }, 0.0f, 1.5f, 0.0f, color, 0 };
			mText = es_font_write(font, Utils::RustText::view(text), &style);
			const EsTextSize written = es_drawn_text_size(mText);
			size = Vector2f(written.width, written.height);
		}
		TextCache(const TextCache&) = delete;
		TextCache& operator=(const TextCache&) = delete;
		~TextCache()
		{
			es_drawn_text_close(mText);
		}

		void draw(unsigned int color) const
		{
			es_drawn_text_set_color(mText, color, nullptr);
			es_drawn_text_draw(mText, nullptr, true);
		}

		Vector2f size;
		EsDrawnText* mText;
	};

	inline Vector2f sizeText(EsFont* font, const std::string& text)
	{
		const EsTextSize size = es_font_text_size(font, Utils::RustText::view(text), 1.5f, 0.0f);
		return Vector2f(size.width, size.height);
	}

	struct Switch : Component
	{
		struct Look
		{
			std::string on, off, onoffauto;
			unsigned int color;
			float height;
			bool isRTL;
		};

		Switch(const EsTextures* textures, const Look& look, const OldControls::Switch& start) :
		    mLook(look), mNow(start), mInitialState(start.mState), mInitialAutoState(start.mAutoState), mImage(textures)
		{
			show();
			mImage.setColorShift(look.color);
			mImage.setResize(0, look.height);
			mSize = mImage.getSize();
		}

		void show()
		{
			const bool isAuto = mNow.mHasAuto && mNow.mAutoState;
			mImage.setImage(isAuto ? mLook.onoffauto : (mNow.mState ? mLook.on : mLook.off));
			if (mLook.isRTL)
				mImage.setFlipX(!isAuto);
		}

		bool changed() const
		{
			return mInitialState != mNow.mState || (mNow.mHasAuto && mInitialAutoState != mNow.mAutoState);
		}

		void onOpacityChanged() override
		{
			mImage.setOpacity(getOpacity());
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent)
		{
			mImage.draw(recorder, parent);
		}

		const Look mLook;
		OldControls::Switch mNow;
		bool mInitialState, mInitialAutoState;
		Image mImage;
	};

	struct Slider : Component
	{
		Slider(const EsTextures* textures, const OldControls::Slider& start, const std::string& suffix, const std::string& knob, unsigned int color) :
		    mNow(start), mSuffix(suffix), mColor(color), mKnob(textures)
		{
			mKnob.mState->place.origin[0] = mKnob.mState->place.origin[1] = 0.5f;
			mKnob.setImage(knob);
			mKnob.setColorShift(color);
		}
		~Slider() override
		{
			if (mFont != nullptr)
				es_font_close(mFont);
		}

		bool isAuto() const
		{
			return mNow.mIsAutoMode && mNow.getAuto();
		}

		float lineLength() const
		{
			return mSize.x() - mKnob.getSize().x() - (mValueCache ? mTextWidth + 4 : 0);
		}

		void setSize(const Vector2f& size)
		{
			mSize = size;
			if (mFont != nullptr)
				es_font_close(mFont);
			mFont = TestFonts::open(static_cast<int>(size.y()));
			onValueChanged();
		}

		void onValueChanged()
		{
			if (mFont != nullptr)
			{
				const std::string val = isAuto() ? "Auto" : mNow.text(mNow.mValue, mSuffix);
				const Vector2f textSize = sizeText(mFont, mNow.text(mNow.mMax, mSuffix));
				mValueCache = std::make_unique<TextCache>(mFont, val, mSize.x() - textSize.x(), (mSize.y() - textSize.y()) / 2, mColor);
				mTextWidth = textSize.x();
			}
			mKnob.setResize(0, mSize.y() * 0.7f);
			if (!isAuto())
				mKnob.setPosition(mNow.place(lineLength()), mSize.y() / 2);
		}

		bool setValue(float value)
		{
			const float before = mNow.mValue;
			mNow.setValue(value);
			onValueChanged();
			return before != value;
		}

		void setAuto(bool autoMode)
		{
			if (autoMode)
				mNow.mValue = mNow.mMin - mNow.mSingleIncrement;
			else if (mNow.getAuto())
				mNow.mValue = mNow.mMin;
			onValueChanged();
		}

		// SliderComponent::input. Whether the callback is called for this value
		bool press(bool isRight, bool isDown, bool& isDone)
		{
			mMoveRate = 0;
			mMoveAccumulator = -500;
			isDone = isDown && (isRight || !isAuto());
			if (!isDone)
				return false;

			const float before = mNow.mValue;
			const float asked = isAuto() ? mNow.mMin : before + (isRight ? mNow.mSingleIncrement : -mNow.mSingleIncrement);
			isRight ? mNow.right() : mNow.left();
			onValueChanged();
			mMoveRate = isRight ? mNow.mSingleIncrement : -mNow.mSingleIncrement;
			return asked != before;
		}

		void update(int deltaTime, std::vector<float>& called)
		{
			if (mMoveRate == 0)
				return;
			mMoveAccumulator += deltaTime;
			while (mMoveAccumulator >= 40)
			{
				const float before = mNow.mValue;
				if (!isAuto() || mMoveRate > 0)
					mNow.repeat(mMoveRate);
				if (mNow.mValue != before)
				{
					onValueChanged();
					called.push_back(mNow.mValue);
				}
				mMoveAccumulator -= 40;
			}
		}

		bool drag(int place)
		{
			const float length = lineLength();
			if (length == 0)
				return false;
			const float before = mNow.mValue;
			const int pos = place < 0 ? 0 : (static_cast<float>(place) >= length ? static_cast<int>(length) : place);
			const bool isLeft = mNow.mIsAutoMode && pos == 0;
			const float value = isLeft ? mNow.mMin - mNow.mSingleIncrement : mNow.mMin + static_cast<float>(pos) / length * (mNow.mMax - mNow.mMin);
			mNow.setValue(value);
			onValueChanged();
			return before != value;
		}

		void setColor(unsigned int color)
		{
			mColor = color;
			mKnob.setColorShift(color);
			onValueChanged();
		}

		void onOpacityChanged() override
		{
			mKnob.setOpacity(getOpacity());
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent)
		{
			if (!recorder.isOnScreen)
				return;

			const unsigned int color = applyColorOpacity(mColor, getOpacity());
			recorder.drawings.push_back({ 'm', { parent.x(), parent.y() }, {} });
			if (mValueCache)
				mValueCache->draw(color);
			recorder.drawings.push_back({ 'r', { mKnob.getSize().x() / 2, mSize.y() / 2 - 1.0f, lineLength(), 2.0f }, { color } });
			if (!isAuto())
				mKnob.draw(recorder, parent);
		}

		OldControls::Slider mNow;
		const std::string mSuffix;
		unsigned int mColor;
		Image mKnob;
		EsFont* mFont = nullptr;
		std::unique_ptr<TextCache> mValueCache;
		float mTextWidth = 0.0f;
		float mMoveRate = 0.0f;
		int mMoveAccumulator = 0;
	};

	struct Button : Component
	{
		struct Look
		{
			std::string path, filledPath;
			float corner[2];
			unsigned int textColor, selectedColor, selectorColor;
		};

		Button(const EsTextures* textures, const Look& look, EsFont* font, bool isUsable) :
		    mLook(look), mFont(font), mIsUsable(isUsable), mBox(textures, look.path, look.corner)
		{
			updateImage();
		}

		void setText(const std::string& text)
		{
			mTextCache = std::make_unique<TextCache>(mFont, text, 0, 0, mLook.textColor);
			const auto padding = static_cast<float>(Math::max(12, 1280 * 0.014));
			const float minWidth = sizeText(mFont, "DELETE").x() + padding;
			setSize(Vector2f(Math::max(mTextCache->size.x() + padding, minWidth), mTextCache->size.y()));
		}

		void setSize(const Vector2f& size)
		{
			mSize = size;
			const float* const padding = mState->place.padding;
			mBox.fitTo(Vector2f(size.x() - padding[0] - padding[2], size.y() - padding[1] - padding[3]), Vector2f(padding[0], padding[1]));
		}

		void updateImage()
		{
			if (!mIsUsable)
			{
				mBox.setImagePath(":/button_filled.png");
				mBox.setColor(0x770000FF);
			}
			else if (mNewColor)
			{
				mBox.setImagePath(mLook.filledPath);
				mBox.setColor(mModdedColor);
			}
			else
			{
				mBox.setColor(mFocused ? mLook.selectorColor : mLook.textColor);
				mBox.setImagePath(mFocused ? mLook.filledPath : mLook.path);
			}
		}

		void onOpacityChanged() override
		{
			mBox.setOpacity(getOpacity());
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent)
		{
			const auto matrix = [&](float x, float y)
			{ recorder.drawings.push_back({ 'm', { x, y }, {} }); };
			const auto rect = [&](float x, float y, float width, float height, unsigned int color)
			{ recorder.drawings.push_back({ 'r', { x, y, width, height }, { color } }); };

			if (mRenderNonFocusedBackground || mFocused)
			{
				es_frame_arrive(mBox.mState.get());
				mBox.render(recorder, parent);
			}
			else
			{
				const float* const padding = mState->place.padding;
				matrix(parent.x(), parent.y());
				rect(padding[0], padding[1], mSize.x() - padding[0] - padding[2], mSize.y() - padding[1] - padding[3], 0x60606025);
			}

			if (mState->isUnderMouse)
			{
				matrix(parent.x(), parent.y());
				rect(0.0f, 0.0f, mSize.x(), mSize.y(), mMousePressed ? 0x00000010 : 0xFFFFFF10);
			}

			if (mTextCache)
			{
				Transform4x4f trans = Transform4x4f::Identity();
				trans.translate(Vector3f(parent.x(), parent.y(), 0));
				trans.translate(Vector3f((mSize.x() - mTextCache->size.x()) / 2, (mSize.y() - mTextCache->size.y()) / 2, 0));
				matrix(trans.r3().x(), trans.r3().y());
				mTextCache->draw(applyColorOpacity(mFocused ? mLook.selectedColor : mLook.textColor, getOpacity()));
			}
		}

		const Look mLook;
		EsFont* const mFont;
		std::unique_ptr<TextCache> mTextCache;
		bool mIsUsable;
		Frame mBox;
		bool mFocused = false;
		bool mNewColor = false;
		unsigned int mModdedColor = 0;
		bool mRenderNonFocusedBackground = true;
		bool mMousePressed = false;
	};
}   // namespace OldMenuControls
