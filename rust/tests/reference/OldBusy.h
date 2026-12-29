#pragma once

// What BusyComponent and AnimatedImageComponent did before they were written in Rust, for the parity test.

#include "reference/OldMenuControls.h"

#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_fonts.h"
#include "es_rust_picture.h"
#include "es_rust_text.h"
#include "utils/RustText.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace OldBusy
{
	inline unsigned int fadeText(unsigned int color, unsigned char opacity)
	{
		const unsigned char alpha = color & 0xFF;
		return (color & 0xFFFFFF00) | ((alpha * opacity) / 255);
	}

	inline Vector2f sizeText(EsFont* font, const std::string& text, float lineSpacing)
	{
		const EsTextSize size = es_font_text_size(font, Utils::RustText::view(text), lineSpacing, 0.0f);
		return Vector2f(size.width, size.height);
	}

	inline std::string wrapText(EsFont* font, const std::string& text, float width)
	{
		std::string out;
		es_font_wrap(font, Utils::RustText::view(text), width, 0.0f, &out, Utils::RustText::append);
		return out;
	}

	inline void setMaxSize(OldMenuControls::Image& image, float width, float height)
	{
		const Vector2f target(width, height);
		if (image.mSize.x() != 0 && image.mSize.y() != 0 && image.mPicture->isMax && !image.mPicture->isMin && image.mPicture->target[0] == width && image.mPicture->target[1] == height)
			return;
		image.mPicture->isMax = true;
		image.mPicture->isMin = false;
		image.mPicture->target[0] = width;
		image.mPicture->target[1] = height;
		image.mSize = target;
		image.resize();
	}

	struct Text
	{
		EsFont* font;
		std::string text;
		int lines = 0;   // TextComponent::MultiLineType: AUTO, MULTILINE, SINGLELINE
		float lineSpacing = 1.2f;
		bool autoX = true;
		bool autoY = true;
		Vector2f size;
		EsDrawnText* cache = nullptr;
		Vector2f cacheSize;

		Text(EsFont* font_, const std::string& text_) : font(font_), text(text_)
		{
			size = sizeText(font, text, lineSpacing);
		}
		Text(const Text&) = delete;
		Text& operator=(const Text&) = delete;
		~Text()
		{
			if (cache != nullptr)
				es_drawn_text_close(cache);
		}

		std::string shownText() const
		{
			return text;
		}

		void onTextChanged()
		{
			if (cache != nullptr)
			{
				es_drawn_text_close(cache);
				cache = nullptr;
			}
			if (autoX)
			{
				std::string shown = shownText();
				if (lines == 2)
				{
					const size_t newline = shown.find('\n');
					if (newline != std::string::npos)
						shown.resize(newline);
				}
				size = sizeText(font, shown, lineSpacing);
			}
			else if (autoY)
			{
				if (lines == 2)
					size[1] = es_font_line(font, 1.5f);
				else
					size[1] = sizeText(font, wrapText(font, shownText(), size.x()), lineSpacing).y();
			}
		}

		void setMultiLine(int value)
		{
			if (lines == value)
				return;
			lines = value;
			onTextChanged();
		}

		void setText(const std::string& value)
		{
			if (text == value)
				return;
			text = value;
			onTextChanged();
		}

		void setSize(float width, float height)
		{
			size = Vector2f(width, height);
			autoX = width == 0.0f;
			autoY = height == 0.0f;
			onTextChanged();
		}

		void buildCache(unsigned int color)
		{
			if (cache != nullptr || text.empty())
				return;
			const int sx = static_cast<int>(size.x());
			const int sy = static_cast<int>(size.y());
			const bool isMultiline = es_text_has_lines(static_cast<uint8_t>(lines), false, size.y(), sy, es_font_line(font, lineSpacing));
			std::string content;
			if (!isMultiline)
			{
				struct Measure
				{
					EsFont* font;
					float lineSpacing;
				};
				Measure measure = { font, lineSpacing };
				es_text_one_line(Utils::RustText::view(text), sx, true, &measure, [](void* context, EsText part)
				    {
					const Measure& with = *static_cast<const Measure*>(context);
					return sizeText(with.font, Utils::RustText::text(part), with.lineSpacing).x(); }, &content, Utils::RustText::append);
			}
			else
				content = wrapText(font, text, static_cast<float>(sx));

			const EsTextStyle style = { { 0.0f, 0.0f }, static_cast<float>(sx), lineSpacing, 0.0f, color, 0 };
			cache = es_font_write(font, Utils::RustText::view(content), &style);
			const EsTextSize written = es_drawn_text_size(cache);
			cacheSize = Vector2f(written.width, written.height);
		}
	};

	struct Busy
	{
		Busy(const TestTextures& textures, EsFont* font_, const std::string& initial, const std::string& backgroundPath, unsigned int edgeColor, unsigned int centerColor, const float corner[2], unsigned int textColor_) :
		    mBackground(textures.old, backgroundPath, corner), mFont(font_), body(font_, initial), mTextColor(textColor_)
		{
			es_frame_set_edge(mBackground.mState.get(), edgeColor);
			es_frame_set_center(mBackground.mState.get(), centerColor);
			loadAnimation(textures.old);
		}

		void loadAnimation(const EsTextures* textures)
		{
			static const char* PATHS[] = { ":/busy_0.svg", ":/busy_1.svg", ":/busy_2.svg", ":/busy_3.svg" };
			for (int i = 0; i < 4; ++i)
			{
				auto image = std::make_unique<OldMenuControls::Image>(textures);
				setMaxSize(*image, mComponentSize.x(), mComponentSize.y());
				image->setImage(PATHS[i]);
				mFrames.push_back(std::move(image));
				mTimes.push_back(300);
			}
			mAnimationCurrent = 0;
			mAnimationAccumulator = 0;
			mAnimationEnabled = true;
		}

		void setTextRequested(const std::string& text)
		{
			if (mRequested == text)
				return;
			mRequested = text;
			const int mode = text.find('\r') != std::string::npos ? 1 : 2;
			body.setMultiLine(mode);
			body.setText(text);
			onSizeChanged();
		}

		void advance(int delta)
		{
			if (!mAnimationEnabled || mFrames.empty())
				return;
			mAnimationAccumulator += delta;
			while (mTimes[mAnimationCurrent] <= mAnimationAccumulator)
			{
				mAnimationCurrent++;
				if (mAnimationCurrent == static_cast<int>(mFrames.size()))
				{
					if (mLoop)
						mAnimationCurrent = 0;
					else
					{
						mAnimationCurrent--;
						mAnimationEnabled = false;
						break;
					}
				}
				mAnimationAccumulator -= mTimes[mAnimationCurrent];
			}
		}

		void setSize(float width, float height)
		{
			mComponentSize = Vector2f(width, height);
			onSizeChanged();
		}

		void setFixedTextWidth(float width)
		{
			mFixedTextWidth = width;
			onSizeChanged();
		}

		void onSizeChanged()
		{
			if (mComponentSize.x() == 0 || mComponentSize.y() == 0)
				return;
			const float middleSpacerWidth = 0.01f * 1280.0f;
			const float letterHeight = es_font_letter_height(mFont);
			const bool multiLine = body.text.find('\r') != std::string::npos;
			float textHeight = letterHeight;
			if (mFixedTextWidth > 0)
			{
				if (multiLine)
				{
					body.setSize(mFixedTextWidth, 0.0f);
					textHeight = body.size.y() - 16.0f;
				}
				else
					body.setSize(mFixedTextWidth, textHeight);
			}
			else if (multiLine)
				textHeight = body.size.y() - 16.0f;
			else
				body.setSize(0.0f, textHeight);

			const float textWidth = body.size.x() + 4.0f;
			mTextHeight = textHeight;

			const float freeX = mComponentSize.x() - (letterHeight + middleSpacerWidth + textWidth);
			mColumn0 = freeX / 2.0f;
			const float freeY = mComponentSize.y() - textHeight;
			mRow0 = freeY / 2.0f;

			mAnimationPos = Vector2f(mColumn0, mRow0);
			mTextPos = Vector2f(mColumn0 + letterHeight + middleSpacerWidth + (textWidth - body.size.x()) / 2.0f, mRow0 + (textHeight - body.size.y()) / 2.0f);

			for (auto& frame : mFrames)
				setMaxSize(*frame, letterHeight, textHeight);

			const float contentWidth = letterHeight + middleSpacerWidth + textWidth;
			const float contentHeight = textHeight + 2.0f;
			// NinePatchComponent::fitTo(size, animationPos, Vector2f::Zero())
			const float inside[2] = { contentWidth, contentHeight };
			const float place[2] = { mAnimationPos.x(), mAnimationPos.y() };
			const float more[2] = { 0.0f, 0.0f };
			float area[4];
			es_frame_around(mBackground.mState.get(), inside, place, more, area);
			mBackground.mSize = Vector2f(area[2], area[3]);
			mBackground.setPosition(area[0], area[1]);
			mHasLayout = true;
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent, const Vector2f& position, const Vector2f& origin, unsigned char opacity, bool backgroundVisible) const
		{
			if (!mHasLayout)
				return;
			const float baseX = parent.x() + position.x() - origin.x() * mComponentSize.x();
			const float baseY = parent.y() + position.y() - origin.y() * mComponentSize.y();

			if (backgroundVisible)
			{
				OldMenuControls::Frame& frame = const_cast<OldMenuControls::Frame&>(mBackground);
				frame.mState->place.opacity = opacity;
				frame.mState->ambientOpacity = 255;
				es_frame_arrive(frame.mState.get());
				frame.render(recorder, Vector2f(baseX, baseY));
			}

			if (mAnimationEnabled || !mFrames.empty())
			{
				OldMenuControls::Image& frame = *const_cast<OldMenuControls::Image*>(mFrames[mAnimationCurrent].get());
				frame.setOpacity(255);
				frame.draw(recorder, Vector2f(baseX + mAnimationPos.x(), baseY + mAnimationPos.y()));
			}

			if ((mTextColor & 0xFF) != 0 && !body.text.empty())
			{
				Text& text = const_cast<Text&>(body);
				text.buildCache(mTextColor);
				if (text.cache != nullptr)
				{
					const float startY = (body.size.y() - text.cacheSize.y()) / 2.0f;
					const float x = baseX + mTextPos.x();
					const float y = baseY + mTextPos.y() + startY;
					recorder.drawings.push_back({ 'm', { x, y }, {} });
					TestFonts::recorder() = &recorder;
					es_drawn_text_set_color(text.cache, fadeText(mTextColor, opacity), nullptr);
					Transform4x4f matrix = Transform4x4f::Identity();
					matrix.translate(Vector3f(x, y, 0.0f));
					const EsTextGlow glow = { 0, 0, { 0.0f, 0.0f }, opacity };
					es_drawn_text_draw_at(text.cache, reinterpret_cast<const float (*)[16]>(&matrix.r0().x()), &glow, nullptr);
					TestFonts::recorder() = nullptr;
				}
			}
		}

		OldMenuControls::Frame mBackground;
		EsFont* mFont;
		Text body;
		unsigned int mTextColor;
		std::vector<std::unique_ptr<OldMenuControls::Image>> mFrames;
		std::vector<int> mTimes;
		bool mLoop = true;
		bool mAnimationEnabled = false;
		int mAnimationAccumulator = 0;
		int mAnimationCurrent = 0;
		float mFixedTextWidth = 0.0f;
		Vector2f mComponentSize;
		Vector2f mAnimationPos;
		Vector2f mTextPos;
		float mTextHeight = 0.0f;
		float mColumn0 = 0.0f;
		float mRow0 = 0.0f;
		bool mHasLayout = false;
		std::string mRequested;
	};

	struct Animation
	{
		Animation(const TestTextures& textures, const std::vector<std::string>& paths, const std::vector<int>& times, bool loop) :
		    mLoop(loop)
		{
			for (size_t i = 0; i < paths.size(); ++i)
			{
				auto image = std::make_unique<OldMenuControls::Image>(textures.old);
				setMaxSize(*image, mSize.x(), mSize.y());
				image->setImage(paths[i]);
				mFrames.push_back(std::move(image));
				mTimes.push_back(times[i]);
			}
			mCurrent = 0;
			mAccumulator = 0;
			mEnabled = true;
		}

		void setSize(float width, float height)
		{
			mSize = Vector2f(width, height);
			for (auto& frame : mFrames)
				setMaxSize(*frame, width, height);
		}

		void advance(int delta)
		{
			if (!mEnabled || mFrames.empty())
				return;
			mAccumulator += delta;
			while (mTimes[mCurrent] <= mAccumulator)
			{
				mCurrent++;
				if (mCurrent == static_cast<int>(mFrames.size()))
				{
					if (mLoop)
						mCurrent = 0;
					else
					{
						mCurrent--;
						mEnabled = false;
						break;
					}
				}
				mAccumulator -= mTimes[mCurrent];
			}
		}

		void reset()
		{
			mCurrent = 0;
			mAccumulator = 0;
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent) const
		{
			if (mFrames.empty())
				return;
			const_cast<OldMenuControls::Image&>(*mFrames[mCurrent]).draw(recorder, parent);
		}

		std::vector<std::unique_ptr<OldMenuControls::Image>> mFrames;
		std::vector<int> mTimes;
		bool mLoop;
		bool mEnabled = false;
		int mAccumulator = 0;
		int mCurrent = 0;
		Vector2f mSize;
	};
}   // namespace OldBusy
