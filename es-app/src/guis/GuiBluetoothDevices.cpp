#include "guis/GuiBluetoothDevices.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiBluetoothDeviceOptions.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "system/SystemServices.h"
#include "es_rust_network_pages.h"
#include "utils/RustText.h"

namespace
{
	std::string networkLabel(EsRowLabel label)
	{
		const std::string words = Utils::RustText::text(label.text);
		return label.isTranslated ? _(words.c_str()) : words;
	}
}   // namespace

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
		addEntry(networkLabel(es_bluetooth_empty_label()), false);

	for (const auto& device : devices)
	{
		const std::string connectedSuffix = _(" (Connected)");
		std::string name;
		es_bluetooth_device_name(Utils::RustText::view(device.name), device.connected, Utils::RustText::view(connectedSuffix), &name, Utils::RustText::append);
		std::string icon;
		es_bluetooth_icon(Utils::RustText::view(device.icon), &icon, Utils::RustText::append);
		addWithDescription(
		    name, device.address, nullptr, [this, device]
		    { mWindow->pushGui(new GuiBluetoothDeviceOptions(mWindow, device, [this]
			      { reload(); })); },
		    icon);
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
		    window->pushGui(new GuiMsgBox(window, networkLabel(es_bluetooth_removed_label(isDone)), _("OK")));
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
