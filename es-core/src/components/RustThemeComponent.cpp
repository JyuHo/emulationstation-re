#include "components/RustThemeComponent.h"

#include "utils/RustText.h"
#include "es_rust_widget.h"

using Property = ThemeData::ThemeElement::Property;

namespace
{
	// The text of the result is the one of the value
	EsWidgetProperty toRust(const Property& value)
	{
		EsWidgetProperty result = {};
		switch (value.type)
		{
		case Property::PropertyType::String:
			result.kind = ES_WIDGET_TEXT;
			result.text = Utils::RustText::view(value.s);
			break;
		case Property::PropertyType::Int:
			result.kind = ES_WIDGET_COLOR;
			result.color = value.i;
			break;
		case Property::PropertyType::Float:
			result = { ES_WIDGET_NUMBER, false, 0, { static_cast<float>(value.f) }, {} };
			break;
		case Property::PropertyType::Bool:
			result.kind = ES_WIDGET_BOOL;
			result.isTrue = value.b;
			break;
		case Property::PropertyType::Pair:
			result = { ES_WIDGET_PAIR, false, 0, { value.v.x(), value.v.y() }, {} };
			break;
		case Property::PropertyType::Rect:
			result = { ES_WIDGET_AREA, false, 0, { value.r.x(), value.r.y(), value.r.z(), value.r.w() }, {} };
			break;
		default:
			break;
		}
		return result;
	}

	// The result is of type Unknown until there is a property
	void take(void* out, const EsWidgetProperty* property)
	{
		auto& result = *static_cast<Property*>(out);
		const float* numbers = property->numbers;
		switch (property->kind)
		{
		case ES_WIDGET_COLOR:
			result = static_cast<unsigned int>(property->color);
			break;
		case ES_WIDGET_NUMBER:
			result = numbers[0];
			break;
		case ES_WIDGET_PAIR:
			result = Vector2f(numbers[0], numbers[1]);
			break;
		case ES_WIDGET_AREA:
			result = Vector4f(numbers[0], numbers[1], numbers[2], numbers[3]);
			break;
		case ES_WIDGET_BOOL:
			result = property->isTrue;
			break;
		case ES_WIDGET_TEXT:
			result = Utils::RustText::text(property->text);
			break;
		default:
			break;
		}
	}
}   // namespace

Property RustThemeComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	Property result;
	result.type = Property::PropertyType::Unknown;
	es_widget_property(state(), Utils::RustText::view(name), &result, take);
	return result.type != Property::PropertyType::Unknown ? result : GuiComponent::getProperty(name);
}

void RustThemeComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	const EsWidgetProperty changed = toRust(value);
	if (es_widget_set_property(state(), Utils::RustText::view(name), &changed, false))
		updateShader();
	else
		GuiComponent::setProperty(name, value);
}

void RustThemeComponent::setFromTheme(const ThemeData::ThemeElement& element)
{
	for (const auto& [name, value] : element.properties)
	{
		const EsWidgetProperty changed = toRust(value);
		es_widget_set_property(state(), Utils::RustText::view(name), &changed, true);
	}
	updateShader();
}

void RustThemeComponent::setFromTheme(const ThemeData::ThemeElement& element, std::initializer_list<const char*> names)
{
	for (const char* name : names)
	{
		const auto it = element.properties.find(name);
		if (it == element.properties.cend())
			continue;

		const EsWidgetProperty changed = toRust(it->second);
		es_widget_set_property(state(), Utils::RustText::view(it->first), &changed, true);
	}
	updateShader();
}

void RustThemeComponent::setShader(const std::string& path)
{
	mShader.path = path;
	updateShader();
}

void RustThemeComponent::updateShader()
{
	if (mShader.path.empty())
		return;

	mShader.parameters.clear();
	es_widget_shader(state(), &mShader.parameters, [](void* out, EsText name, EsText value)
	    { (*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(name)] = Utils::RustText::text(value); });
}
