#include "components/ScrollbarComponent.h"
#include "es_rust.h"
#include "ThemeData.h"
#include "utils/RustText.h"

ScrollbarComponent::ScrollbarComponent(Window* window)
    : GuiComponent(window), mMin(0),
      mMax(0), mPage(1), mPosition(0), mCornerSize(0.01), mScrollSize(0.008), mVisibleTime(0), mFadeOutTime(0), mColor(0), mAlignment(0), mVertical(true), mEnabled(false)
{
	
}

void ScrollbarComponent::setContainerBounds(Vector3f position, Vector2f size, bool vertical)
{
	mVertical = vertical;

	const float list[4] = { position.x(), position.y(), size.x(), size.y() };
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	float place[4];
	es_scrollbar_place(static_cast<uint8_t>(mAlignment), list, screen, mScrollSize, mVertical, place);
	setPosition(place[0], place[1]);
	setSize(place[2], place[3]);
}

void ScrollbarComponent::onCursorChanged()
{
	if (!mEnabled)
		return;

	mVisible = true;
	const EsScrollShowing showing = es_scrollbar_show();
	mVisibleTime = showing.shown;
	mFadeOutTime = showing.leaving;
}

void ScrollbarComponent::setScrollPosition(float position)
{
	if (mPosition == position)
		return;

	mPosition = position;
	onCursorChanged();
}

void ScrollbarComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (!mEnabled)
		return;

	EsScrollShowing showing = { mVisibleTime, mFadeOutTime };
	if (!es_scrollbar_update(&showing, deltaTime))
		mVisible = false;

	mVisibleTime = showing.shown;
	mFadeOutTime = showing.leaving;
}

void ScrollbarComponent::render(const Transform4x4f& parentTrans)
{
	if (!mEnabled || !mVisible || mMin == mMax || mColor == 0)
		return;

	if (mPage >= mMax)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::setMatrix(trans);

	GuiComponent::renderChildren(trans);

	const EsScrollRange range = { mMax, mPage, mPosition };
	float thumb[2];
	es_scrollbar_thumb(&range, mVertical ? mSize.y() : mSize.x(), mVertical ? Renderer::getScreenWidth() : Renderer::getScreenHeight(), thumb);

	const float radius = (mVertical ? mSize.x() : mSize.y()) * mCornerSize;
	const unsigned int color = es_color_fade(mColor, es_scrollbar_opacity({ mVisibleTime, mFadeOutTime }));

	// Renderer::drawRect(0, 0, mSize.x(), mSize.y(), 0xFF0000FF);

	if (mVertical)
	{
		if (mCornerSize == 0 || mSize.x() < radius / 2.0)
			Renderer::drawRect(0, thumb[0], mSize.x(), thumb[1], color);
		else
			Renderer::drawRoundRect(0, thumb[0], mSize.x(), thumb[1], radius, color);
	}
	else
	{
		if (mCornerSize == 0 || mSize.x() < radius / 2.0)
			Renderer::drawRect(thumb[0], 0, thumb[1], mSize.y(), color);
		else
			Renderer::drawRoundRect(thumb[0], 0, thumb[1], mSize.y(), radius, color);
	}
}

void ScrollbarComponent::fromTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, const std::string& containerType)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, containerType);
	if (!elem)
		return;
	
	if (elem->has("scrollbarColor"))
	{
		mEnabled = true;
		setColor(elem->get<unsigned int>("scrollbarColor"));
	}

	if (elem->has("scrollbarSize"))
		setScrollSize(elem->get<float>("scrollbarSize"));

	if (elem->has("scrollbarCorner"))
		setCornerSize(elem->get<float>("scrollbarCorner"));

	mAlignment = elem->has("scrollbarAlignment") ? es_scrollbar_side(Utils::RustText::view(elem->get<std::string>("scrollbarAlignment"))) : 0;
}

void ScrollbarComponent::loadFromMenuTheme()
{ 
	auto theme = ThemeData::getMenuTheme();
	if (theme == nullptr || theme->Background.scrollbarColor == 0)
	{
		mEnabled = false;
		return;
	}
	
	if (theme->Background.scrollbarColor == 1) // Auto
		setColor((theme->Text.color & 0xFFFFFF00) | 0x00000050);
	else
		setColor(theme->Background.scrollbarColor);

	mScrollSize = theme->Background.scrollbarSize;
	mCornerSize = theme->Background.scrollbarCorner;

	mAlignment = es_scrollbar_side(Utils::RustText::view(theme->Background.scrollbarAlignment));
	mEnabled = true; 
	mVisible = true;
}