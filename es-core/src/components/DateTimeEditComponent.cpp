#include "components/DateTimeEditComponent.h"

#include <utility>

#include "LocaleES.h"
#include "es_rust_date_time.h"
#include "resources/Font.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <ctime>

namespace
{
	int64_t currentTime(void*)
	{
		return static_cast<int64_t>(Utils::Time::now());
	}

	int64_t toTime(void*, EsDateTimeFields date)
	{
		tm fields{};
		fields.tm_year = date.year;
		fields.tm_mon = date.month;
		fields.tm_mday = date.day;
		fields.tm_hour = date.hour;
		fields.tm_min = date.minute;
		fields.tm_sec = date.second;
		fields.tm_isdst = date.isDst;
		return static_cast<int64_t>(mktime(&fields));
	}

	void fromTime(void*, int64_t value, EsDateTimeFields* out)
	{
		const time_t time = static_cast<time_t>(value);
		tm fields{};
		if (const tm* local = localtime(&time))
			fields = *local;
		else
		{
			fields.tm_mday = 1;
			fields.tm_isdst = -1;
		}
		*out = { fields.tm_year, fields.tm_mon, fields.tm_mday, fields.tm_hour, fields.tm_min, fields.tm_sec, fields.tm_isdst };
	}

	void appendText(void* out, EsAppend append, const std::string& text)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void systemDateFormat(void*, void* out, EsAppend append)
	{
		appendText(out, append, Utils::Time::getSystemDateFormat());
	}

	void elapsed(void*, int64_t time, void* out, EsAppend append)
	{
		appendText(out, append, Utils::Time::getElapsedSinceString(static_cast<time_t>(time)));
	}

	void unknown(void*, void* out, EsAppend append)
	{
		appendText(out, append, _("Unknown"));
	}

	EsDateTimeSize measureText(void* context, EsText text)
	{
		Font* font = static_cast<Font*>(context);
		if (!font)
			return { 0.0f, 0.0f };

		const Vector2f size = font->sizeText(Utils::RustText::text(text));
		return { size.x(), size.y() };
	}

	EsDateTimeDisplayMode toFfiMode(DateTimeEditComponent::DisplayMode mode)
	{
		switch (mode)
		{
		case DateTimeEditComponent::DISP_DATE:
			return ES_DATE_TIME_DATE;
		case DateTimeEditComponent::DISP_DATE_TIME:
			return ES_DATE_TIME_DATE_TIME;
		case DateTimeEditComponent::DISP_RELATIVE_TO_NOW:
			return ES_DATE_TIME_RELATIVE_TO_NOW;
		}
		return ES_DATE_TIME_DATE;
	}
}   // namespace

EsDateTimeOps dateTimeOperations(Font* font)
{
	return { font, currentTime, toTime, fromTime, systemDateFormat, elapsed, unknown, measureText };
}

// Editable date/time field: formatting, text cache, theme application and
// rendering. Editing input lives in DateTimeEditComponentInput.cpp. The date
// format selects the display order and marks which components can be changed
// with up/down; relative mode refreshes once per second.
DateTimeEditComponent::DateTimeEditComponent(Window* window, DisplayMode dispMode)
    : GuiComponent(window), mState(es_date_time_edit_new())
{
	auto menuTheme = ThemeData::getMenuTheme();

	mFont = menuTheme->Text.font;
	mColor = menuTheme->Text.color;

	setDisplayMode(dispMode);

	updateTextCache();
	es_date_time_edit_set_auto_size(mState, true);
}

DateTimeEditComponent::~DateTimeEditComponent()
{
	es_date_time_edit_free(mState);
}

void DateTimeEditComponent::setDisplayMode(DisplayMode mode)
{
	EsDateTimeOps ops = dateTimeOperations(nullptr);
	es_date_time_edit_set_display_mode(mState, toFfiMode(mode), &ops);
	updateTextCache();
}

void DateTimeEditComponent::update(int deltaTime)
{
	if (es_date_time_edit_update(mState, deltaTime))
		updateTextCache();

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

		float box[4];
		if (es_date_time_edit_box(mState, box))
			Renderer::drawRect(box[0], box[1], box[2], box[3], 0x00000022, 0x00000022);
	}
}

void DateTimeEditComponent::setValue(const std::string& val)
{
	EsDateTimeOps ops = dateTimeOperations(nullptr);
	es_date_time_edit_set_value(mState, Utils::RustText::view(val), &ops);
	updateTextCache();
}

std::string DateTimeEditComponent::getValue() const
{
	std::string value;
	es_date_time_edit_value(mState, &value, Utils::RustText::append);
	return value;
}

std::shared_ptr<Font> DateTimeEditComponent::getFont() const
{
	return mFont ? mFont : Font::get(FONT_SIZE_MEDIUM);
}

void DateTimeEditComponent::updateTextCache()
{
	std::shared_ptr<Font> font = getFont();
	EsDateTimeOps ops = dateTimeOperations(font.get());

	std::string dispString;
	es_date_time_edit_display(mState, &ops, &dispString, Utils::RustText::append);

	mTextCache = std::unique_ptr<TextCache>(font->buildTextCache(dispString, 0, 0, mColor));

	EsDateTimeEditText update = {};
	es_date_time_edit_text_built(mState, Utils::RustText::view(dispString), mTextCache->metrics.size.x(), mTextCache->metrics.size.y(), &ops, &update);
	if (update.resized)
	{
		mSize = Vector2f(update.width, update.height);
		if (getParent())
			getParent()->onSizeChanged();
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

	es_date_time_edit_set_auto_size(mState, false);
	updateTextCache();
}

void DateTimeEditComponent::setUppercase(bool uppercase)
{
	es_date_time_edit_set_uppercase(mState, uppercase);
	updateTextCache();
}

void DateTimeEditComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "datetime");
	if (!elem)
		return;

	// We set the auto size BEFORE calling GuiComponent::applyTheme because it calls
	// setSize(), which will call updateTextCache(), which will reset mSize if
	// auto size is on, ignoring the theme's value.
	if (properties & ThemeFlags::SIZE)
		es_date_time_edit_set_auto_size(mState, !elem->has("size"));

	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	if (properties & COLOR && elem->has("color"))
		setColor(elem->get<unsigned int>("color"));

	if (properties & FORCE_UPPERCASE && elem->has("forceUppercase"))
		setUppercase(elem->get<bool>("forceUppercase"));

	setFont(Font::getFromTheme(elem, properties, mFont));
}
