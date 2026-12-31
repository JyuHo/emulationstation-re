#include "components/ScrollbarComponent.h"

#include "es_rust_core_components_a.h"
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

	const bool hasColor = elem->has("scrollbarColor");
	const bool hasSize = elem->has("scrollbarSize");
	const bool hasCorner = elem->has("scrollbarCorner");
	const std::string side = elem->has("scrollbarAlignment") ? elem->get<std::string>("scrollbarAlignment") : "";
	es_components_scrollbar_from_theme(state(), hasColor, hasColor ? elem->get<unsigned int>("scrollbarColor") : 0, hasSize,
	    hasSize ? elem->get<float>("scrollbarSize") : 0.0f, hasCorner, hasCorner ? elem->get<float>("scrollbarCorner") : 0.0f,
	    Utils::RustText::view(side));
}

void ScrollbarComponent::loadFromMenuTheme()
{
	const auto theme = ThemeData::getMenuTheme();
	const bool hasTheme = theme != nullptr;
	std::string alignment;
	if (hasTheme)
		alignment = theme->Background.scrollbarAlignment;
	es_components_scrollbar_from_menu(state(), hasTheme, hasTheme ? theme->Background.scrollbarColor : 0, hasTheme ? theme->Text.color : 0,
	    hasTheme ? theme->Background.scrollbarSize : 0.0f, hasTheme ? theme->Background.scrollbarCorner : 0.0f,
	    Utils::RustText::view(alignment));
}
