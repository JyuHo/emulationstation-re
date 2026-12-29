#include "components/ScrollableContainer.h"

#include "es_rust_scrollable.h"
#include "math/Vector2i.h"
#include "renderers/Renderer.h"

#include <vector>

ScrollableContainer::ScrollableContainer(Window* window)
    : GuiComponent(window), mState(es_scrollable_new())
{
}

ScrollableContainer::~ScrollableContainer()
{
	es_scrollable_free(mState);
}

void ScrollableContainer::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::pushClipRect(rect);

	float scroll[2];
	es_scrollable_position(mState, scroll);
	trans.translate(-Vector3f(scroll[0], scroll[1], 0));
	Renderer::setMatrix(trans);

	GuiComponent::renderChildren(trans);

	Renderer::popClipRect();
}

void ScrollableContainer::setAutoScroll(bool autoScroll)
{
	es_scrollable_set_auto_scroll(mState, autoScroll);
}

void ScrollableContainer::update(int deltaTime)
{
	std::vector<EsScrollableChild> list;
	list.reserve(mChildren.size());
	for (size_t i = 0; i < mChildren.size(); i++)
	{
		const Vector3f position = mChildren.at(i)->getPosition();
		const Vector2f size = mChildren.at(i)->getSize();
		list.push_back({ { position.x(), position.y() }, { size.x(), size.y() } });
	}

	const float size[2] = { mSize.x(), mSize.y() };
	const EsScrollableChildren children = { list.data(), list.size() };
	es_scrollable_update(mState, deltaTime, size, children);

	GuiComponent::update(deltaTime);
}

void ScrollableContainer::reset()
{
	es_scrollable_reset(mState);
}
