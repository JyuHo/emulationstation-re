#pragma once

#ifndef ES_CORE_COMPONENTS_NETWORK_COMPONENT_H
#define ES_CORE_COMPONENTS_NETWORK_COMPONENT_H

#include "components/ImageComponent.h"
#include "watchers/WatchersManager.h"

class Window;
struct EsNetworkIcon;

class NetworkIconComponent : public ImageComponent, IWatcherNotify
{
  public:
	NetworkIconComponent(Window* window);
	~NetworkIconComponent() override;

	std::string getThemeTypeName() override
	{
		return "networkIcon";
	}

	void update(int deltaTime) override;
	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	void OnWatcherChanged(IWatcher* component) override;

  private:
	EsNetworkIcon* mState;
};

#endif   // ES_CORE_COMPONENTS_NETWORK_COMPONENT_H
