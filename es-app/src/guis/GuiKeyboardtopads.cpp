#include "guis/GuiKeyboardtopads.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Window.h"
#include "components/TextComponent.h"
#include "es_rust_keyboard_pads.h"
#include "guis/GuiLoading.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

GuiKeyboardtopads::GuiKeyboardtopads(Window* window, const Keyboardtopad& ktp)
    : GuiSettings(window, _("KEYBOARDTOPADS"), true), mConfig(ktp.config), mDevicePath(ktp.device_path),
      mPads(es_pads_new(view(ApiSystem::getInstance()->getKeyboardtopadConfig(ktp.config))), es_pads_close), mNeedsSave(false)
{
	addTab(_("PLAYER 1"));
	addTab(_("PLAYER 2"));
	addTab(_("PLAYER 3"));
	addTab(_("PLAYER 4"));
	addTab(_("HOTKEYS"));
	setOnTabIndexChanged([this]
	    { loadActivePage(); });

	loadActivePage();

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	else
		mMenu.setPosition((mSize.x() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);

	onFinalize([this]
	    { save(); });
}

void GuiKeyboardtopads::save()
{
	if (!mNeedsSave)
		return;

	const EsPadsMissing missing = es_pads_missing(mPads.get());
	for (size_t i = 0; i < missing.names; i++)
		mWindow->displayNotificationMessage(_U("\uF013  ") + _("KEYS DEFINED BUT JOYSTICK NOT NAMED"));
	for (size_t i = 0; i < missing.keys; i++)
		mWindow->displayNotificationMessage(_U("\uF013  ") + _("JOYSTICK NAMED BUT NO KEYS DEFINED"));

	es_pads_commands(mPads.get(), view(mConfig), nullptr, [](void*, const uint8_t* command, size_t length)
	    { ApiSystem::getInstance()->runKeyboardtopadCommand(text({ command, length })); });
	mWindow->displayNotificationMessage(_("UNPLUG AND REPLUG THE DEVICE TO APPLY"));
}

void GuiKeyboardtopads::loadActivePage()
{
	mMenu.clear();
	mMenu.clearButtons();

	if (static_cast<size_t>(getTabIndex()) == ES_PADS_HOTKEYS)
		loadHotkeysPage();
	else
		loadPlayerPage();

	mMenu.addButton(_("BACK"), _("go back"), [this]
	    { close(); });
}

std::string GuiKeyboardtopads::keyOf(const std::string& value)
{
	return text(es_pads_key(mPads.get(), getTabIndex(), view(value)));
}

// The key that is pressed goes to the row, and leaves the one it was on
void GuiKeyboardtopads::askKey(const std::string& value, const std::shared_ptr<TextComponent>& shown)
{
	const auto detect = [path = mDevicePath](auto)
	{ return ApiSystem::getInstance()->detectEvKey(path); };

	const auto accept = [this, value, shown](const std::string& key)
	{
		mNeedsSave = true;
		shown->setValue(key);
		updateSize();

		const EsPadsAssigned assigned = es_pads_assign(mPads.get(), getTabIndex(), view(value), view(key));
		if (assigned.isTaken)
			mWindow->displayNotificationMessage(_U("\uF013  ") + _("KEY ASSIGNED TWICE"), 1000);
		if (assigned.isMoved)
			loadActivePage();
	};
	mWindow->pushGui(new GuiLoading<std::string>(mWindow, _("PRESS A KEY OR WAIT 4 SECONDS TO CLEAR"), detect, accept));
}

std::vector<HelpPrompt> GuiKeyboardtopads::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
