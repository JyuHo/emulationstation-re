#include "components/StackPanelComponent.h"
#include "es_rust.h"
#include "Window.h"
#include "renderers/Renderer.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"

StackPanelComponent::StackPanelComponent(Window* window) : GuiComponent(window), mHorizontal(true), mReverse(false), mSeparator(0.0f)
{
	mClipChildren = true;
}

void StackPanelComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	if (Settings::DebugImage())
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF00FF50, 0xFF00FF50);
	}

	if (mClipChildren)
		Renderer::pushClipRect(rect);

	GuiComponent::renderChildren(trans);

	if (mClipChildren)
		Renderer::popClipRect();
}


void StackPanelComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "stackpanel");
	if (!elem)
		return;

	if (elem->has("orientation"))
		mHorizontal = (elem->get<std::string>("orientation") != "vertical");

	if (elem->has("reverse"))
		mReverse = elem->get<bool>("reverse");

	if (elem->has("separator"))
	{
		mSeparator = elem->get<float>("separator");
		if (mSeparator > 0 && mSeparator < 1)
		{
			Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
			mSeparator *= mHorizontal ? scale.y() : scale.x();
		}
	}

	performLayout();
}


void StackPanelComponent::recalcLayout()
{
	GuiComponent::recalcLayout();
	performLayout();
}

void StackPanelComponent::setSize(float w, float h)
{
	auto size = Vector2f(w, h);
	if (size == mSize)
		return;

	mSize = size;
	onSizeChanged();	
}

void StackPanelComponent::onSizeChanged()
{
	performLayout();
}

void StackPanelComponent::performLayout()
{
	recalcChildrenLayout();

	EsStack stack = es_stack_start(&mSize.x(), mSeparator, mHorizontal, mReverse);

	for (auto child : mChildren)
	{
		if (!child->isVisible())
			continue;

		auto* image = dynamic_cast<ImageComponent*>(child);
		const bool isPicture = image != nullptr && image->getTargetIsMax();
		const bool isText = mHorizontal && dynamic_cast<TextComponent*>(child) != nullptr;

		// The width of a line, or the height of a column, is the one of the component
		const EsStackRoom room = mHorizontal ? es_stack_room(&stack, child->getSize().x()) : EsStackRoom{};
		const Vector2f size = mHorizontal ? Vector2f(room.width, mSize.y()) : Vector2f(mSize.x(), child->getSize().y());

		if (isPicture)
			image->setMaxSize(mHorizontal ? child->getSize().x() : size.x(), size.y());
		else if (isText)
		{
			child->setSize(0, size.y());
			child->setSize(Math::min(size.x(), child->getSize().x()), size.y());
		}
		else if (child->getSize() != size)
			child->setSize(size);

		const auto origin = child->getOrigin();
		const auto position = child->getPosition();
		const EsStackItem item = { { child->getSize().x(), child->getSize().y() }, { origin.x(), origin.y() }, { position.x(), position.y() }, isPicture };
		float place[2];
		es_stack_add(&stack, &item, mHorizontal ? &room : nullptr, isText, place);
		child->setPosition(place[0], place[1]);
	}
}

void StackPanelComponent::update(int deltaTime)
{	
	Vector2f szBefore;
	for (auto child : mChildren)
		if (child->isVisible())
			szBefore += child->getSize();

	GuiComponent::update(deltaTime);

	Vector2f szAfter;
	for (auto child : mChildren)
		if (child->isVisible())
			szAfter += child->getSize();

	if ((szBefore != szAfter) || (mLastSize != Vector2f::Zero() && mLastSize != szAfter))
		performLayout();

	mLastSize = szAfter;
}