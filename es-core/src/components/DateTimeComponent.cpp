#include "components/DateTimeComponent.h"

#include "Log.h"
#include "es_rust_date_time.h"
#include "utils/RustText.h"

EsDateTimeOps dateTimeOperations(Font* font);

namespace
{
	const EsDateTimeOps& componentOperations()
	{
		static const EsDateTimeOps ops = dateTimeOperations(nullptr);
		return ops;
	}
}   // namespace

// Text component that renders a timestamp either with a strftime-style format
// or as elapsed time ("5 minutes ago"). An unset timestamp renders the
// translated "Unknown" label instead of the epoch.
DateTimeComponent::DateTimeComponent(Window* window)
    : TextComponent(window), mState(es_date_time_component_new(&componentOperations()))
{
	onTextChanged();
}

DateTimeComponent::DateTimeComponent(Window* window, const std::string& text, const std::shared_ptr<Font>& font, unsigned int color, Alignment align,
    Vector3f pos, Vector2f size, unsigned int bgcolor)
    : TextComponent(window, text, font, color, align, pos, size, bgcolor), mState(es_date_time_component_new(&componentOperations()))
{
	onTextChanged();
}

DateTimeComponent::~DateTimeComponent()
{
	es_date_time_component_free(mState);
}

void DateTimeComponent::setValue(const std::string& val)
{
	es_date_time_component_set_value(mState, Utils::RustText::view(val), &componentOperations());
	onTextChanged();
}

std::string DateTimeComponent::getValue() const
{
	std::string value;
	es_date_time_component_value(mState, &value, Utils::RustText::append);
	return value;
}

void DateTimeComponent::setFormat(const std::string& format)
{
	es_date_time_component_set_format(mState, Utils::RustText::view(format));
	onTextChanged();
}

void DateTimeComponent::setDisplayRelative(bool displayRelative)
{
	es_date_time_component_set_display_relative(mState, displayRelative);
	onTextChanged();
}

void DateTimeComponent::onTextChanged()
{
	std::string text;
	es_date_time_component_text(mState, &componentOperations(), &text, Utils::RustText::append);
	mText = text;

	TextComponent::onTextChanged();
}

void DateTimeComponent::render(const Transform4x4f& parentTrans)
{
	TextComponent::render(parentTrans);
}

void DateTimeComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "datetime");
	if (!elem)
		return;

	if (elem->has("displayRelative"))
		setDisplayRelative(elem->get<bool>("displayRelative"));

	if (elem->has("format"))
		setFormat(elem->get<std::string>("format"));

	if (properties & COLOR && elem->has("color"))
		setColor(elem->get<unsigned int>("color"));

	setRenderBackground(false);
	if (properties & COLOR && elem->has("backgroundColor"))
	{
		setBackgroundColor(elem->get<unsigned int>("backgroundColor"));
		setRenderBackground(true);
	}

	if (properties & ALIGNMENT && elem->has("alignment"))
	{
		std::string str = elem->get<std::string>("alignment");
		if (str == "left")
			setHorizontalAlignment(ALIGN_LEFT);
		else if (str == "center")
			setHorizontalAlignment(ALIGN_CENTER);
		else if (str == "right")
			setHorizontalAlignment(ALIGN_RIGHT);
		else
			LOG(LogError) << "Unknown text alignment string: " << str;
	}

	if (properties & FORCE_UPPERCASE && elem->has("forceUppercase"))
		setUppercase(elem->get<bool>("forceUppercase"));

	if (properties & LINE_SPACING && elem->has("lineSpacing"))
		setLineSpacing(elem->get<float>("lineSpacing"));

	setFont(Font::getFromTheme(elem, properties, mFont));
}
