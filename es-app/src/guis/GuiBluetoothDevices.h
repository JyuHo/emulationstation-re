#pragma once
#ifndef ES_APP_GUIS_GUI_BLUETOOTH_DEVICES_H
#define ES_APP_GUIS_GUI_BLUETOOTH_DEVICES_H

#include "components/MenuComponent.h"

#include <vector>

// The paired devices. Each one opens its options, and they can all be removed at once
class GuiBluetoothDevices : public MenuComponent
{
  public:
	explicit GuiBluetoothDevices(Window* window);

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	void load();
	void reload();
	void addButtons();
	void center();
	void removeAll();

	bool mHasDevices;
};

#endif   // ES_APP_GUIS_GUI_BLUETOOTH_DEVICES_H
