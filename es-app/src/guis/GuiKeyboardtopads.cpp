#include "guis/GuiKeyboardtopads.h"
#include "components/OptionListComponent.h"
#include "guis/GuiLoading.h"

GuiKeyboardtopads::GuiKeyboardtopads(Window* window, const Keyboardtopad& ktp)
    : GuiSettings(window, _("KEYBOARDTOPADS"), true)
{
	m_ktp = ktp;
	m_devices = ApiSystem::getInstance()->getKeyboardtopadDevices(m_ktp.config);
	m_need_save = false;

	// force 4 devices minimum and 1 hotkey
	int n_joystick = countJoystickDevice("joystick");
	for (unsigned int i = n_joystick; i < 4; i++)
	{
		KeyboardtopadDevice dev;
		dev.type = "joystick";
		m_devices.push_back(dev);
	}

	int n_hotkey = countJoystickDevice("hotkeys");
	if (n_hotkey == 0)
	{
		KeyboardtopadDevice dev;
		dev.type = "hotkeys";
		m_devices.push_back(dev);
	}

	addTab(_("PLAYER 1"));
	addTab(_("PLAYER 2"));
	addTab(_("PLAYER 3"));
	addTab(_("PLAYER 4"));
	addTab(_("HOTKEYS"));
	setOnTabIndexChanged([this, ktp]
	    { loadActivePage(ktp.device_path); });

	loadActivePage(m_ktp.device_path);

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	else
		mMenu.setPosition((mSize.x() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);

	onFinalize([this, window]
	    {
		if (this->m_need_save)
		{
			for (unsigned int d = 0; d < this->m_devices.size(); d++)
			{
				if (this->m_devices[d].type == "joystick" && this->m_devices[d].name == "" && this->m_devices[d].keys.size() > 0)
					window->displayNotificationMessage(_U("\uF013  ") + _("KEYS DEFINED BUT JOYSTICK NOT NAMED"));

				if (this->m_devices[d].type == "joystick" && this->m_devices[d].name != "" && this->m_devices[d].keys.size() == 0)
					window->displayNotificationMessage(_U("\uF013  ") + _("JOYSTICK NAMED BUT NO KEYS DEFINED"));
			}

			ApiSystem::getInstance()->saveKeyboardtopads(this->m_ktp, this->m_devices);
			window->displayNotificationMessage(_("UNPLUG AND REPLUG THE DEVICE TO APPLY"));
		} });
}

void GuiKeyboardtopads::loadActivePage(const std::string& device_path)
{
	mMenu.clear();
	mMenu.clearButtons();

	switch (this->getTabIndex())
	{
	case 0:
	case 1:
	case 2:
	case 3:
		loadPlayerPage(this->getTabIndex() + 1, device_path);
		break;
	case 4:
		loadHotkeysPage(device_path);
		break;
	}

	mMenu.addButton(_("BACK"), _("go back"), [this]
	    { close(); });
}

KeyboardtopadDevice* GuiKeyboardtopads::getJoystickDevice(int n)
{
	int x = 0;

	for (unsigned int i = 0; i < m_devices.size(); i++)
	{
		if (m_devices[i].type == "joystick")
		{
			if (x == n)
				return &(m_devices[i]);
			x++;
		}
	}

	return nullptr;
}

KeyboardtopadDevice* GuiKeyboardtopads::getHotkeyDevice()
{
	for (unsigned int i = 0; i < m_devices.size(); i++)
		if (m_devices[i].type == "hotkeys")
			return &(m_devices[i]);

	return nullptr;
}

int GuiKeyboardtopads::countJoystickDevice(const std::string& type)
{
	int n = 0;

	for (unsigned int i = 0; i < m_devices.size(); i++)
		if (m_devices[i].type == type)
			n++;

	return n;
}

void GuiKeyboardtopads::declareEvKey(Window* window, const std::string& device_path, const std::function<void(std::string)>& func)
{
	window->pushGui(new GuiLoading<std::string>(window, _("PRESS A KEY OR WAIT 4 SECONDS TO CLEAR"), [this, device_path, func](auto gui)
	    {
		m_need_save = true;
		return ApiSystem::getInstance()->detectEvKey(device_path); }, func));
}

std::string GuiKeyboardtopads::getNameForInput(KeyboardtopadDevice* device, const std::string& value)
{
	for (unsigned int i = 0; i < device->keys.size(); i++)
		if (device->keys[i].value == value)
			return device->keys[i].name;

	return "";
}

std::vector<HelpPrompt> GuiKeyboardtopads::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
