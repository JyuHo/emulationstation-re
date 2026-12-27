#pragma once

#include <mutex>
#include "GuiComponent.h"
#include "es_rust_notifications.h"

class ComponentGrid;
class NinePatchComponent;
class TextComponent;
class Window;

class VolumeInfoComponent : public GuiComponent
{
public:
	VolumeInfoComponent(Window* window, bool actionLine = true);
	~VolumeInfoComponent() override;

	void render(const Transform4x4f& parentTrans) override;
	void update(int deltaTime) override;

	void reset()
	{
		mVolume.level = -1;
	}

private:
	NinePatchComponent* mFrame;
	TextComponent*		mLabel;

	EsVolume mVolume = { -1, 0, -1 };
};