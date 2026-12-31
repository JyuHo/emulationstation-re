#include "BindingManager.h"

#include "components/ImageComponent.h"
#include "components/StackPanelComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "utils/MathExpr.h"
#include "utils/StringUtil.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"
#include "LocaleES.h"

#include <time.h>

// ComponentBinding
/////////////////////////////////////////////////////////////////////////////////////////////

ComponentBinding::ComponentBinding(GuiComponent* comp, IBindable* parent)
{
	mParent = parent;
	mComponent = comp;
	mTypeName = mComponent->getTag();
}

BindableProperty ComponentBinding::getProperty(const std::string& name)
{
	auto prop = mComponent->getProperty(name);

	switch (prop.type)
	{
	case ThemeData::ThemeElement::Property::PropertyType::String:
		return prop.s;
	case ThemeData::ThemeElement::Property::PropertyType::Int:
		return (int)prop.i;
	case ThemeData::ThemeElement::Property::PropertyType::Bool:
		return prop.b;
	case ThemeData::ThemeElement::Property::PropertyType::Float:
		return prop.f;
	default:
		break;
	}

	return BindableProperty::Null;
}

/////////////////////////////////////////////////////////////////////////////////////////////
// GridTemplateBinding
/////////////////////////////////////////////////////////////////////////////////////////////

GridTemplateBinding::GridTemplateBinding(GuiComponent* comp, const std::string& label, IBindable* parent)
    : ComponentBinding(comp, parent)
{
	mLabel = label;
}

BindableProperty GridTemplateBinding::getProperty(const std::string& name)
{
	using Utils::RustText::text;
	using Utils::RustText::view;
	if (name == "label" || name == "h" || name == "y")
	{
		const auto size = mComponent->getSize();
		EsText label{};
		float number = 0.0f;
		const EsCoreTemplateKind kind = es_core_grid_template_property(view(name), view(mLabel), size.x(), size.y(), &label, &number);
		if (kind == ES_CORE_TEMPLATE_LABEL)
			return text(label);
		if (kind == ES_CORE_TEMPLATE_NUMBER)
			return number;
	}

	return ComponentBinding::getProperty(name);
}
