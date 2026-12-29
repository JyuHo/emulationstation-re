#pragma once
#ifndef ES_CORE_COMPONENTS_SCROLLABLE_CONTAINER_H
#define ES_CORE_COMPONENTS_SCROLLABLE_CONTAINER_H

#include "GuiComponent.h"

struct EsScrollable;

class ScrollableContainer : public GuiComponent
{
public:
	ScrollableContainer(Window* window);
	~ScrollableContainer() override;

	void setAutoScroll(bool autoScroll);
	void reset();

	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

private:
  EsScrollable* mState;
};

#endif // ES_CORE_COMPONENTS_SCROLLABLE_CONTAINER_H
