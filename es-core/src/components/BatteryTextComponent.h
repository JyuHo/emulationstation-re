#pragma once

#ifndef ES_CORE_COMPONENTS_BATTTEXT_COMPONENT_H
#define ES_CORE_COMPONENTS_BATTTEXT_COMPONENT_H

#include "components/TextComponent.h"
#include "watchers/WatchersManager.h"

class Window;
struct EsBatteryText;

class BatteryTextComponent : public TextComponent, IWatcherNotify
{
  public:
	BatteryTextComponent(Window* window);
	~BatteryTextComponent() override;

	std::string getThemeTypeName() override
	{
		return "batteryText";
	}

	void update(int deltaTime) override;

	void OnWatcherChanged(IWatcher* component) override;

  private:
	EsBatteryText* mState;
};

#endif   // ES_CORE_COMPONENTS_BATTTEXT_COMPONENT_H
