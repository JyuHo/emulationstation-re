#pragma once
// The C++ code that es-utils/src/text_field.rs replaced: TextEditComponent*.cpp and TextTyping.cpp. The font has letters
// of the same width, and the renderer writes down what it is asked.
// render() had its two transforms in the wrong order: the tests only move the component, where it does not matter.

#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cstring>
#include <string>

#define TEXT_PADDING_HORIZ 10
#define TEXT_PADDING_VERT 2
#define CURSOR_REPEAT_START_DELAY 500
#define CURSOR_REPEAT_SPEED 28
#define BLINKTIME 1000

namespace Utils::TextTyping
{
	void type(const char* typed, std::string& text, unsigned int& cursor);
}

namespace
{
	const size_t KOREAN_SIZE = 3;   // bytes of a Korean character

	bool joinsPrevious(const char* typed, const std::string& text, size_t cursor)
	{
		return Utils::String::getKoreanCharType(typed) != Utils::String::KoreanCharType::NONE && cursor >= KOREAN_SIZE &&
		    Utils::String::isKorean(text.substr(cursor - KOREAN_SIZE, KOREAN_SIZE).c_str());
	}
}   // namespace

inline void Utils::TextTyping::type(const char* typed, std::string& text, unsigned int& cursor)
{
	if (typed[0] == '\b')
	{
		const size_t start = Utils::String::prevCursor(text, cursor);
		text.erase(start, cursor - start);
		cursor = static_cast<unsigned int>(start);
	}
	else if (joinsPrevious(typed, text, cursor))
		Utils::String::koreanTextInput(typed, text, cursor);
	else
	{
		text.insert(cursor, typed);
		cursor += static_cast<unsigned int>(strlen(typed));
	}
}

namespace OldTextField
{
	constexpr int DEVICE_KEYBOARD = -1;
	constexpr const char* BUTTON_OK = "ok";

	struct Input
	{
		int id;
		int value;
	};

	// The buttons that the input is mapped to
	struct Pad
	{
		int device;
		std::string mapped;

		bool isMappedLike(const std::string& name, const Input&) const { return mapped == name; }
		bool isMappedTo(const std::string& name, const Input&) const { return mapped == name; }
	};

	struct Font
	{
		float height = 20;

		float getHeight() const { return height; }
		Vector2f sizeText(const std::string& text) const { return Vector2f(text.size() * 7.25f, height); }
		Vector2f getWrappedTextCursorOffset(const std::string& text, float width, size_t stop) const
		{
			const int columns = std::max(1, (int)(width / 7.25f));
			const int letters = (int)std::min(stop, text.size());
			return Vector2f((letters % columns) * 7.25f, (letters / columns) * height);
		}
	};

	struct Renderer
	{
		inline static bool isVisible = true;
		inline static Vector2i clipPos, clipDim;
		inline static Transform4x4f matrix;
		inline static float rect[4] = {};
		inline static unsigned int color = 0;   // 0 if there is no cursor

		static int getScreenRect(const Transform4x4f&, const Vector2f&) { return 0; }
		static bool isVisibleOnScreen(int) { return isVisible; }
		static void pushClipRect(const Vector2i& pos, const Vector2i& dim)
		{
			clipPos = pos;
			clipDim = dim;
		}
		static void popClipRect() {}
		static void setMatrix(const Transform4x4f& transform) { matrix = transform; }
		static void drawRect(float x, float y, float w, float h, unsigned int one, unsigned int)
		{
			rect[0] = x;
			rect[1] = y;
			rect[2] = w;
			rect[3] = h;
			color = one;
		}
	};

	struct TextEditComponent
	{
		std::string mText;
		bool mFocused = false;
		bool mEditing = false;
		unsigned int mCursor = 0;
		int mCursorRepeatTimer = 0;
		int mCursorRepeatDir = 0;
		Vector2f mScrollOffset = Vector2f(0, 0);
		Font font;
		Font* mFont = &font;
		int mBlinkTime = 0;
		bool mTextCache = false;
		Vector2f mSize = Vector2f(0, 0);
		Transform4x4f mTransform = Transform4x4f::Identity();
		unsigned char mOpacity = 255;
		unsigned int mColor = 0;

		Transform4x4f getTransform() const { return mTransform; }
		Vector2f getSize() const { return mSize; }
		unsigned char getOpacity() const { return mOpacity; }
		void renderChildren(const Transform4x4f&) {}
		void startEditing() { mEditing = true; }
		void stopEditing() { mEditing = false; }
		void onTextChanged()
		{
			if (mCursor > mText.length())
				mCursor = (unsigned int)mText.length();
		}
		void setValue(const std::string& val)
		{
			mText = val;
			onTextChanged();
		}
		void update(int deltaTime)
		{
			mBlinkTime += deltaTime;
			if (mBlinkTime >= BLINKTIME)
				mBlinkTime = 0;

			updateCursorRepeat(deltaTime);
		}

		void updateCursorRepeat(int deltaTime);
		void moveCursor(int amt);
		void setCursor(size_t pos);
		void onCursorChanged();
		void textInput(const char* text);
		bool input(const Pad& config, Input input);
		void render(const Transform4x4f& parentTrans);
		bool isMultiline();
		Vector2f getTextAreaPos() const;
		Vector2f getTextAreaSize() const;
	};

	inline void TextEditComponent::updateCursorRepeat(int deltaTime)
	{
		if (mCursorRepeatDir == 0)
			return;

		mCursorRepeatTimer += deltaTime;
		while (mCursorRepeatTimer >= CURSOR_REPEAT_SPEED)
		{
			moveCursor(mCursorRepeatDir);
			mCursorRepeatTimer -= CURSOR_REPEAT_SPEED;
		}
	}

	inline void TextEditComponent::moveCursor(int amt)
	{
		mCursor = (unsigned int)Utils::String::moveCursor(mText, mCursor, amt);
		onCursorChanged();
	}

	inline void TextEditComponent::setCursor(size_t pos)
	{
		if (pos == std::string::npos)
			mCursor = (unsigned int)mText.length();
		else
			mCursor = (int)pos;

		moveCursor(0);
	}

	inline void TextEditComponent::onCursorChanged()
	{
		if (isMultiline())
		{
			Vector2f textSize = mFont->getWrappedTextCursorOffset(mText, getTextAreaSize().x(), mCursor);

			if (mScrollOffset.y() + getTextAreaSize().y() < textSize.y() + mFont->getHeight())   // need to scroll down?
			{
				mScrollOffset[1] = textSize.y() - getTextAreaSize().y() + mFont->getHeight();
			}
			else if (mScrollOffset.y() > textSize.y())   // need to scroll up?
			{
				mScrollOffset[1] = textSize.y();
			}
		}
		else
		{
			Vector2f cursorPos = mFont->sizeText(mText.substr(0, mCursor));

			if (mScrollOffset.x() + getTextAreaSize().x() < cursorPos.x())
			{
				mScrollOffset[0] = cursorPos.x() - getTextAreaSize().x();
			}
			else if (mScrollOffset.x() > cursorPos.x())
			{
				mScrollOffset[0] = cursorPos.x();
			}
		}
	}

	inline void TextEditComponent::textInput(const char* text)
	{
		if (mEditing)
		{
			mCursorRepeatDir = 0;
			Utils::TextTyping::type(text, mText, mCursor);
		}

		onTextChanged();
		onCursorChanged();
	}

	inline bool TextEditComponent::input(const Pad& config, Input input)
	{
		bool const cursor_left = (config.device != DEVICE_KEYBOARD && config.isMappedLike("left", input)) ||
		    (config.device == DEVICE_KEYBOARD && input.id == SDLK_LEFT);
		bool const cursor_right = (config.device != DEVICE_KEYBOARD && config.isMappedLike("right", input)) ||
		    (config.device == DEVICE_KEYBOARD && input.id == SDLK_RIGHT);

		if (input.value == 0)
		{
			if (cursor_left || cursor_right)
				mCursorRepeatDir = 0;

			return false;
		}

		bool const cursor_up = (config.device != DEVICE_KEYBOARD && config.isMappedLike("up", input)) ||
		    (config.device == DEVICE_KEYBOARD && input.id == SDLK_UP);
		bool const cursor_down = (config.device != DEVICE_KEYBOARD && config.isMappedLike("down", input)) ||
		    (config.device == DEVICE_KEYBOARD && input.id == SDLK_DOWN);

		if (cursor_up || cursor_down)
		{
			if (mEditing)
				stopEditing();

			return false;
		}

		if ((config.isMappedTo(BUTTON_OK, input) || (config.device == DEVICE_KEYBOARD && input.id == SDLK_RETURN)) && mFocused && !mEditing)
		{
			startEditing();
			return true;
		}

		if (mEditing)
		{
			if (config.device == DEVICE_KEYBOARD && input.id == SDLK_RETURN)
			{
				if (isMultiline())
				{
					textInput("\n");
				}
				else
				{
					stopEditing();
					return false;
				}

				return true;
			}

			if ((config.device == DEVICE_KEYBOARD && input.id == SDLK_ESCAPE))   // || (config.device != DEVICE_KEYBOARD && config.isMappedTo(BUTTON_BACK, input)))
			{
				stopEditing();
				return false;
			}

			if (cursor_left || cursor_right)
			{
				mBlinkTime = 0;
				mCursorRepeatDir = cursor_left ? -1 : 1;
				mCursorRepeatTimer = -(CURSOR_REPEAT_START_DELAY - CURSOR_REPEAT_SPEED);
				moveCursor(mCursorRepeatDir);
				return true;
			}
			else if (config.device == DEVICE_KEYBOARD)
			{
				switch (input.id)
				{
				case SDLK_HOME:
					setCursor(0);
					return true;

				case SDLK_END:
					setCursor(std::string::npos);
					return true;

				case SDLK_DELETE:
					if (mCursor < mText.length())
					{
						// Fake as Backspace one char to the right
						moveCursor(1);
						textInput("\b");
					}
					return true;
				}

				// All input on keyboard
				return true;
			}
		}

		return false;
	}

	inline void TextEditComponent::render(const Transform4x4f& parentTrans)
	{
		Transform4x4f trans = getTransform() * parentTrans;

		auto rect = Renderer::getScreenRect(trans, mSize);
		if (!Renderer::isVisibleOnScreen(rect))
			return;

		renderChildren(trans);

		// text + cursor rendering
		// offset into our "text area" (padding)
		trans.translation() += Vector3f(getTextAreaPos().x(), getTextAreaPos().y(), 0);

		Vector2i clipPos((int)trans.translation().x(), (int)trans.translation().y());
		Vector3f dimScaled = trans * Vector3f(getTextAreaSize().x(), getTextAreaSize().y(), 0);   // use "text area" size for clipping
		Vector2i clipDim((int)(dimScaled.x() - trans.translation().x()), (int)(dimScaled.y() - trans.translation().y()));
		Renderer::pushClipRect(clipPos, clipDim);

		trans.translate(Vector3f(-mScrollOffset.x(), -mScrollOffset.y(), 0));
		Renderer::setMatrix(trans);

		if (mTextCache)
		{
			}

		// pop the clip early to allow the cursor to be drawn outside of the "text area"
		Renderer::popClipRect();

		// draw cursor
		// if(mEditing)
		{
			Vector2f cursorPos;
			if (isMultiline())
			{
				cursorPos = mFont->getWrappedTextCursorOffset(mText, getTextAreaSize().x(), mCursor);
			}
			else
			{
				cursorPos = mFont->sizeText(mText.substr(0, mCursor));
				cursorPos[1] = 0;
			}

			if (!mEditing || mBlinkTime < BLINKTIME / 2 || mCursorRepeatDir != 0)
			{
				float cursorHeight = mFont->getHeight() * 0.8f;

				auto cursorColor = (mColor & 0xFFFFFF00) | getOpacity();
				if (!mEditing)
					cursorColor = (mColor & 0xFFFFFF00) | (unsigned char)(getOpacity() * 0.25f);

				Renderer::drawRect(cursorPos.x(), cursorPos.y() + (mFont->getHeight() - cursorHeight) / 2, 2.0f, cursorHeight, cursorColor, cursorColor);   // 0x000000FF
			}
		}
	}

	inline bool TextEditComponent::isMultiline()
	{
		return (getSize().y() > mFont->getHeight() * 1.25f);
	}

	inline Vector2f TextEditComponent::getTextAreaPos() const
	{
		return Vector2f(TEXT_PADDING_HORIZ / 2.0f, TEXT_PADDING_VERT / 2.0f);
	}

	inline Vector2f TextEditComponent::getTextAreaSize() const
	{
		return Vector2f(mSize.x() - TEXT_PADDING_HORIZ, mSize.y() - TEXT_PADDING_VERT);
	}
}   // namespace OldTextField
