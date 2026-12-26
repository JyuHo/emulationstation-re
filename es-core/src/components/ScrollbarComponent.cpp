#include "components/ScrollbarComponent.h"

#include "es_rust_widget.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"
#include "ThemeData.h"

ScrollbarComponent::ScrollbarComponent(Window* window)
    : RustComponent(window)
{
	es_scrollbar_init(state());
}

bool ScrollbarComponent::isEnabled() const
{
	return es_scrollbar_is_enabled(state());
}

void ScrollbarComponent::setContainerBounds(const Vector3f& position, const Vector2f& size, bool vertical)
{
	const float list[4] = { position.x(), position.y(), size.x(), size.y() };
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	es_scrollbar_follow(state(), list, screen, vertical);
}

void ScrollbarComponent::setRange(float min, float max, float pageSize)
{
	es_scrollbar_set_range(state(), min, max, pageSize);
}

void ScrollbarComponent::setScrollPosition(float position)
{
	es_scrollbar_set_position(state(), position);
}

void ScrollbarComponent::onCursorChanged()
{
	es_scrollbar_show(state());
}

void ScrollbarComponent::setColor(unsigned int color)
{
	es_scrollbar_set_color(state(), color);
}

void ScrollbarComponent::fromTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, const std::string& containerType)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, containerType);
	if (!elem)
		return;

	if (elem->has("scrollbarColor"))
	{
		es_scrollbar_enable(state(), true);
		setColor(elem->get<unsigned int>("scrollbarColor"));
	}

	if (elem->has("scrollbarSize"))
		es_scrollbar_set_thickness(state(), elem->get<float>("scrollbarSize"));

	if (elem->has("scrollbarCorner"))
		es_scrollbar_set_corner(state(), elem->get<float>("scrollbarCorner"));

	const std::string side = elem->has("scrollbarAlignment") ? elem->get<std::string>("scrollbarAlignment") : "";
	es_scrollbar_set_side(state(), Utils::RustText::view(side));
}

void ScrollbarComponent::loadFromMenuTheme()
{
	const auto theme = ThemeData::getMenuTheme();
	const bool isEnabled = theme != nullptr && theme->Background.scrollbarColor != 0;
	es_scrollbar_enable(state(), isEnabled);
	if (!isEnabled)
		return;

	const bool isAutomatic = theme->Background.scrollbarColor == 1;
	setColor(isAutomatic ? (theme->Text.color & 0xFFFFFF00) | 0x00000050 : theme->Background.scrollbarColor);
	es_scrollbar_set_thickness(state(), theme->Background.scrollbarSize);
	es_scrollbar_set_corner(state(), theme->Background.scrollbarCorner);
	es_scrollbar_set_side(state(), Utils::RustText::view(theme->Background.scrollbarAlignment));
	setVisible(true);
}
