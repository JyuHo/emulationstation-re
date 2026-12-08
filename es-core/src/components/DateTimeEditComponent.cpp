#include "components/DateTimeEditComponent.h"

#include <utility>

#include "resources/Font.h"
#include "utils/StringUtil.h"

// Editable date/time field: formatting, text cache, theme application and
// rendering. Editing input lives in DateTimeEditComponentInput.cpp. The date
// format selects the display order and marks which components can be changed
// with up/down; relative mode refreshes once per second.
DateTimeEditComponent::DateTimeEditComponent(Window* window, DisplayMode dispMode)
    : GuiComponent(window),
      mEditing(false), mEditIndex(0), mRelativeUpdateAccumulator(0), mUppercase(false), mAutoSize(true)
{
	auto menuTheme = ThemeData::getMenuTheme();

	mFont = menuTheme->Text.font;
	mColor = menuTheme->Text.color;

	mDayIndex = 0;
	mMonthIndex = 1;
	mYearIndex = 2;
	setDisplayMode(dispMode);

	updateTextCache();
	mAutoSize = true;
}

void DateTimeEditComponent::setDisplayMode(DisplayMode mode)
{
	mDisplayMode = mode;

	// Record the position of each date component in the formatted string so
	// left/right can stop on the year, month and day fields. The indices follow
	// the system format, which may order them differently per locale.
	switch (mode)
	{
	case DISP_DATE:
		mDateFormat = Utils::Time::getSystemDateFormat();
		break;
	case DISP_DATE_TIME:
		mDateFormat = Utils::Time::getSystemDateFormat() + " %H:%M:%S";
		break;
	case DISP_RELATIVE_TO_NOW:
		mDateFormat = "";
		break;
	}

	mDayIndex = 0;
	mMonthIndex = 1;
	mYearIndex = 2;

	if (!mDateFormat.empty())
	{
		int index = 0;

		const char* pc = mDateFormat.c_str();
		while (*pc)
		{
			if (*pc == '%')
			{
				pc++;

				switch (*pc)
				{
				case 'y':
				case 'Y':
					mYearIndex = index;
					index++;
					break;
				case 'm':
					mMonthIndex = index;
					index++;
					break;
				case 'd':
					mDayIndex = index;
					index++;
					break;
				}
			}

			pc++;
		}
	}

	updateTextCache();
}

void DateTimeEditComponent::update(int deltaTime)
{
	if (mDisplayMode == DISP_RELATIVE_TO_NOW)
	{
		mRelativeUpdateAccumulator += deltaTime;
		if (mRelativeUpdateAccumulator > 1000)
		{
			mRelativeUpdateAccumulator = 0;
			updateTextCache();
		}
	}

	GuiComponent::update(deltaTime);
}

void DateTimeEditComponent::render(const Transform4x4f& parentTrans)
{
	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	if (mTextCache)
	{
		// vertically center
		Vector3f off(0, (mSize.y() - mTextCache->metrics.size.y()) / 2, 0);
		trans.translate(off);

		Renderer::setMatrix(trans);

		std::shared_ptr<Font> font = getFont();

		mTextCache->setColor((mColor & 0xFFFFFF00) | getOpacity());
		font->renderTextCache(mTextCache.get());

		if (mEditing)
		{
			if (mEditIndex >= 0 && (unsigned int)mEditIndex < mCursorBoxes.size())
			{
				Renderer::drawRect(mCursorBoxes[mEditIndex][0], mCursorBoxes[mEditIndex][1],
				    mCursorBoxes[mEditIndex][2], mCursorBoxes[mEditIndex][3], 0x00000022, 0x00000022);
			}
		}
	}
}

void DateTimeEditComponent::setValue(const std::string& val)
{
	mTime = val;
	updateTextCache();
}

std::string DateTimeEditComponent::getValue() const
{
	return mTime;
}

DateTimeEditComponent::DisplayMode DateTimeEditComponent::getCurrentDisplayMode() const
{
	return mDisplayMode;
}

std::string DateTimeEditComponent::getDisplayString() const
{
	if (mDisplayMode == DISP_RELATIVE_TO_NOW)
		return Utils::Time::getElapsedSinceString(mTime.getTime());

	if (mTime.getTime() == 0)
		return "";

	return Utils::Time::timeToString(mTime, mDateFormat);
}

std::shared_ptr<Font> DateTimeEditComponent::getFont() const
{
	return mFont ? mFont : Font::get(FONT_SIZE_MEDIUM);
}

void DateTimeEditComponent::updateTextCache()
{
	// Rebuilds the glyph cache and the per-field cursor rectangles. The boxes
	// are derived from the rendered separators ('/', '-', '.') so the highlight
	// matches the actual system date order. In auto-size mode the component
	// takes the text size and asks its parent to lay out again. Empty and
	// relative strings skip the cursor boxes because there is nothing to edit.
	// The cache owns its glyph texture and is replaced on every change.
	// mAutoSize is left alone here so a theme-provided size survives the rebuild.
	const std::string dispString = mUppercase ? Utils::String::toUpper(getDisplayString()) : getDisplayString();

	std::shared_ptr<Font> font = getFont();
	mTextCache = std::unique_ptr<TextCache>(font->buildTextCache(dispString, 0, 0, mColor));

	if (mAutoSize)
	{
		mSize = mTextCache->metrics.size;

		if (getParent())
			getParent()->onSizeChanged();
	}

	// Set up cursor positions
	mCursorBoxes.clear();

	// The edit boxes are rebuilt from the rendered string: separators mark the
	// end of each field and the preceding field's width gives the highlight
	// rectangle used while editing.
	if (dispString.empty() || mDisplayMode == DISP_RELATIVE_TO_NOW)
		return;

	int lastSep = 0;
	int i = 0;
	while (true)
	{
		char c = dispString[i];
		if (c == '/' || c == '-' || c == '.' || c == 0)
		{
			auto before = lastSep == 0 ? "" : dispString.substr(0, lastSep);
			auto offset = font->sizeText(before);

			auto sub = dispString.substr(lastSep, i - lastSep);
			auto size = font->sizeText(sub);

			mCursorBoxes.push_back(Vector4f(offset[0], offset[1] - size[1], size[0], size[1]));

			lastSep = i + 1;
		}

		if (c == 0)
			break;

		i++;
	}
}

void DateTimeEditComponent::setColor(unsigned int color)
{
	mColor = color;
	if (mTextCache)
		mTextCache->setColor(color);
}

void DateTimeEditComponent::setFont(std::shared_ptr<Font> font)
{
	mFont = std::move(font);
	updateTextCache();
}

void DateTimeEditComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mAutoSize = false;
	updateTextCache();
}

void DateTimeEditComponent::setUppercase(bool uppercase)
{
	mUppercase = uppercase;
	updateTextCache();
}

void DateTimeEditComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "datetime");
	if (!elem)
		return;

	// We set mAutoSize BEFORE calling GuiComponent::applyTheme because it calls
	// setSize(), which will call updateTextCache(), which will reset mSize if
	// mAutoSize == true, ignoring the theme's value.
	if (properties & ThemeFlags::SIZE)
		mAutoSize = !elem->has("size");

	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	if (properties & COLOR && elem->has("color"))
		setColor(elem->get<unsigned int>("color"));

	if (properties & FORCE_UPPERCASE && elem->has("forceUppercase"))
		setUppercase(elem->get<bool>("forceUppercase"));

	setFont(Font::getFromTheme(elem, properties, mFont));
}
