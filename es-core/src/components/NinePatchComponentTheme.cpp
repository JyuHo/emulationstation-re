#include "components/NinePatchComponent.h"

#include "ThemeData.h"

using Property = ThemeData::ThemeElement::Property;

void NinePatchComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "ninepatch");
	if (!elem)
		return;

	if (properties & ThemeFlags::PATH && elem->has("path"))
		setImagePath(elem->get<std::string>("path"));

	if (properties & ThemeFlags::COLOR)
		setFromTheme(*elem, { "color", "centerColor", "edgeColor" });

	setFromTheme(*elem, { "cornerSize", "animateColor", "animateColorTime" });
	forgetBehind();

	if (elem->has("padding"))
	{
		const Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

		const auto padding = elem->get<Vector4f>("padding");
		if (abs(padding.x()) < 1 && abs(padding.y()) < 1 && abs(padding.z()) < 1 && abs(padding.w()) < 1)
			setPadding(padding * Vector4f(scale.x(), scale.y(), scale.x(), scale.y()));
		else
			setPadding(padding);   // Pixel size
	}
}

Property NinePatchComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	return name == "path" ? Property(mPath) : RustThemeComponent::getProperty(name);
}

void NinePatchComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	if (name == "path" && value.type == Property::PropertyType::String)
	{
		setImagePath(value.s);
		return;
	}

	RustThemeComponent::setProperty(name, value);
	if (name == "color" || name == "centerColor" || name == "edgeColor" || name == "cornerSize")
		forgetBehind();
}
