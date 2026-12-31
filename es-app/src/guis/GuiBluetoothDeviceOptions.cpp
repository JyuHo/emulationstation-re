#include "guis/GuiBluetoothDeviceOptions.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

// The choices are in Rust: rust/es-utils/src/network_pages.rs
GuiBluetoothDeviceOptions::GuiBluetoothDeviceOptions(Window* window, const SystemServices::Bluetooth::Device& device, const std::function<void()>& onComplete)
    : MenuComponent(window, _("DEVICE OPTIONS")), mDevice(device), mOnComplete(onComplete)
{
	setSubTitle(device.name);

	for (const auto& choice : es_device_choices(device.connected).choices)
	{
		const std::string button = Utils::RustText::text(choice.button.text);
		addButton(_(button.c_str()), Utils::String::toLower(button), [this, choice]
		    { ask(choice); });
	}
	addButton(_("BACK"), "back", [this]
	    { delete this; });

	setCursorToButtons();   // there is nothing else
	setPosition((Renderer::getScreenWidth() - getSize().x()) / 2, (Renderer::getScreenHeight() - getSize().y()) / 2);
}

void GuiBluetoothDeviceOptions::ask(const EsDeviceChoice& choice)
{
	const std::string question = Utils::RustText::text(choice.question.text);
	const std::string translated = _(question.c_str());
	std::string text;
	es_device_question(Utils::RustText::view(translated), Utils::RustText::view(mDevice.name), &text, Utils::RustText::append);
	mWindow->pushGui(new GuiMsgBox(
	    mWindow, text, _("YES"), [this, action = choice.action]
	    { run(action); },
	    _("NO"), nullptr));
}

static bool act(EsDeviceAction action, const std::string& address)
{
	switch (action)
	{
	case EsDeviceAction::Connect:
		return ApiSystem::getInstance()->connectBluetoothDevice(address);
	case EsDeviceAction::Disconnect:
		return ApiSystem::getInstance()->disconnectBluetoothDevice(address);
	default:
		return ApiSystem::getInstance()->removeBluetoothDevice(address);
	}
}

void GuiBluetoothDeviceOptions::run(EsDeviceAction action)
{
	mWindow->pushGui(new GuiLoading<bool>(
	    mWindow, _("PLEASE WAIT"), [action, address = mDevice.address](auto /*gui*/)
	    { return act(action, address); },
	    [this](bool isDone)
	    {
		    Window* window = mWindow;
		    if (mOnComplete)
			    mOnComplete();
		    delete this;

		    if (!isDone)
			    window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED")));
	    }));
}

bool GuiBluetoothDeviceOptions::input(InputConfig* config, Input input)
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

std::vector<HelpPrompt> GuiBluetoothDeviceOptions::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = MenuComponent::getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	return prompts;
}
