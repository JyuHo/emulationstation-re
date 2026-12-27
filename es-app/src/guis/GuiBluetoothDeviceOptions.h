#pragma once
#ifndef ES_APP_GUIS_GUI_BLUETOOTH_DEVICE_OPTIONS_H
#define ES_APP_GUIS_GUI_BLUETOOTH_DEVICE_OPTIONS_H

#include "components/MenuComponent.h"
#include "es_rust_network_pages.h"
#include "system/SystemServices.h"

#include <functional>
#include <string>

// Connects, disconnects or forgets a device: only buttons, each one asks first
class GuiBluetoothDeviceOptions : public MenuComponent
{
  public:
	// "onComplete" once something was done, even if it failed
	GuiBluetoothDeviceOptions(Window* window, const SystemServices::Bluetooth::Device& device, const std::function<void()>& onComplete);

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	void ask(const EsDeviceChoice& choice);
	void run(EsDeviceAction action);

	SystemServices::Bluetooth::Device mDevice;
	std::function<void()> mOnComplete;
};

#endif   // ES_APP_GUIS_GUI_BLUETOOTH_DEVICE_OPTIONS_H
