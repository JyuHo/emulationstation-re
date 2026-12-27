#include "guis/GuiBluetoothDevices.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiBluetoothDeviceOptions.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "system/SystemServices.h"

GuiBluetoothDevices::GuiBluetoothDevices(Window* window)
    : MenuComponent(window, _("BLUETOOTH DEVICE LIST")), mHasDevices(false)
{
	load();
	addButtons();
	center();
}

void GuiBluetoothDevices::addButtons()
{
	if (mHasDevices)
		addButton(_("REMOVE ALL"), "manual input", [this]
		    { removeAll(); });
	addButton(_("BACK"), "back", [this]
	    { delete this; });
}

void GuiBluetoothDevices::center()
{
	const float left = (Renderer::getScreenWidth() - getSize().x()) / 2;
	if (Renderer::ScreenSettings::fullScreenMenus())
		setPosition(left, (Renderer::getScreenHeight() - getSize().y()) / 2);
	else
		setPosition(left, Renderer::getScreenHeight() * 0.15f);
}

void GuiBluetoothDevices::load()
{
	const auto devices = SystemServices::Bluetooth::pairedDevices();
	mHasDevices = !devices.empty();

	clear();
	if (devices.empty())
		addEntry(_("NO BLUETOOTH DEVICES FOUND"), false);

	for (const auto& device : devices)
	{
		const std::string name = device.connected ? device.name + _(" (Connected)") : device.name;
		addWithDescription(
		    name, device.address, nullptr, [this, device]
		    { mWindow->pushGui(new GuiBluetoothDeviceOptions(mWindow, device.address, device.name, device.connected, [this]
			      { reload(); })); },
		    device.icon.empty() ? "unknown" : device.icon);
	}

	updateSize();
}

void GuiBluetoothDevices::reload()
{
	load();
	if (!mHasDevices)
	{
		// there is nothing left to remove
		clearButtons();
		addButtons();
	}
	center();
}

void GuiBluetoothDevices::removeAll()
{
	mWindow->pushGui(new GuiLoading<bool>(
	    mWindow, _("PLEASE WAIT"), [](auto /*gui*/)
	    { return ApiSystem::getInstance()->forgetBluetoothControllers(); },
	    [this](bool isDone)
	    {
		    Window* window = mWindow;
		    delete this;
		    window->pushGui(new GuiMsgBox(window, isDone ? _("BLUETOOTH DEVICES HAVE BEEN DELETED.") : _("AN ERROR OCCURRED"), _("OK")));
	    }));
}

bool GuiBluetoothDevices::input(InputConfig* config, Input input)
{
	if (MenuComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiBluetoothDevices::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = MenuComponent::getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	if (mHasDevices)
		prompts.push_back(HelpPrompt(BUTTON_OK, _("OPTIONS")));
	return prompts;
}
