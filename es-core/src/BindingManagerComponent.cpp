#include "BindingManager.h"

#include "components/ImageComponent.h"
#include "components/StackPanelComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "utils/MathExpr.h"
#include "utils/StringUtil.h"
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
	if (name == "label")
		return mLabel;

	if (name == "h")
	{
		auto size = mComponent->getSize();
		if (size.x() != 0)
			return (size.y() / size.x());

		return 1.0f;
	}

	if (name == "y")
	{
		auto size = mComponent->getSize();
		if (size.y() != 0)
			return (size.x() / size.y());

		return 1.0f;
	}

	return ComponentBinding::getProperty(name);
}
