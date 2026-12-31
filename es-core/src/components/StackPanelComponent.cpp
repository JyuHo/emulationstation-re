#include "components/StackPanelComponent.h"
#include "es_rust.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"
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
		mHorizontal = es_components_stack_orientation(Utils::RustText::view(elem->get<std::string>("orientation")));

	if (elem->has("reverse"))
		mReverse = elem->get<bool>("reverse");

	if (elem->has("separator"))
	{
		const float value = elem->get<float>("separator");
		const Vector2f screen((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
		Vector2f parentSize;
		const bool hasParent = getParent() != nullptr;
		if (hasParent)
			parentSize = getParent()->getSize();
		mSeparator = es_components_stack_separator(value, mHorizontal, hasParent ? &parentSize.x() : nullptr, &screen.x());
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
		const bool isTextComponent = dynamic_cast<TextComponent*>(child) != nullptr;
		const bool isText = es_components_stack_is_text(mHorizontal, isTextComponent);
		const EsComponentStackKind kind = es_components_stack_kind(mHorizontal, isPicture, isTextComponent);
		const Vector2f childSize = child->getSize();

		// The width of a line, or the height of a column, is the one of the component
		const EsStackRoom room = mHorizontal ? es_stack_room(&stack, childSize.x()) : EsStackRoom{};
		Vector2f size;
		es_components_stack_child_size(mHorizontal, &mSize.x(), room.width, &childSize.x(), &size.x());

		switch (kind)
		{
		case ES_COMPONENT_STACK_PICTURE:
		{
			Vector2f maxSize;
			es_components_stack_picture_max(mHorizontal, &childSize.x(), &mSize.x(), &maxSize.x());
			image->setMaxSize(maxSize.x(), maxSize.y());
			break;
		}
		case ES_COMPONENT_STACK_TEXT:
		{
			child->setSize(0, size.y());
			const Vector2f natural = child->getSize();
			Vector2f finalSize;
			es_components_stack_text_size(size.x(), natural.x(), size.y(), &finalSize.x());
			child->setSize(finalSize);
			break;
		}
		case ES_COMPONENT_STACK_NORMAL:
		default:
			if (child->getSize() != size)
				child->setSize(size);
			break;
		}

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

	if (es_components_stack_needs_layout(&szBefore.x(), &szAfter.x(), &mLastSize.x()))
		performLayout();

	mLastSize = szAfter;
}