#pragma once

#ifndef ES_CORE_COMPONENTS_BATTERYICON_COMPONENT_H
#define ES_CORE_COMPONENTS_BATTERYICON_COMPONENT_H

#include "components/ImageComponent.h"
#include "watchers/WatchersManager.h"

class Window;
struct EsBatteryIcon;

class BatteryIconComponent : public ImageComponent, IWatcherNotify
{
  public:
	BatteryIconComponent(Window* window);
	~BatteryIconComponent() override;

	std::string getThemeTypeName() override
	{
		return "batteryIcon";
	}

	void update(int deltaTime) override;
	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	void OnWatcherChanged(IWatcher* component) override;

  private:
	EsBatteryIcon* mState;
};

#endif   // ES_CORE_COMPONENTS_NETWORK_COMPONENT_H
