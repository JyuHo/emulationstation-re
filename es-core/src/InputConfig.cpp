// Input configuration of one device. It maps the named actions used by the UI
// and the emulator launchers ("up", "a", "hotkey"...) to the raw buttons,
// axes, hats, keys or CEC events reported by SDL, and reads and writes that
// mapping as the inputConfig element of es_input.xml. Lookups ignore case and
// axis mappings can be reversed, which the joystick-to-dpad fallbacks use.
// The file also formats button names and icons for the help bar and swaps the
// south/east labels when the InvertButtons option is set. Under udev it
// records the parent syspath (USB or Bluetooth) so the same physical pad keeps
// its configuration across ports, and AssignActionButtons() refreshes the
// OK/BACK globals after a settings change. Unknown event types are rejected
// when the file is loaded. Mapped events are matched by device, type, id and
// value, and reversed axes compare their opposite sign.

#include "InputConfig.h"

#include "Log.h"
#include "Settings.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"

#ifdef HAVE_UDEV
#include <libudev.h>
#include "utils/FileSystemUtil.h"
#endif

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	EsCoreInputValue coreValue(const Input& input)
	{
		return { input.device, static_cast<int32_t>(input.type), input.id, input.value, input.configured };
	}

	Input coreInput(const EsCoreInputValue& input)
	{
		return Input(input.device, static_cast<InputType>(input.kind), input.id, input.value, input.configured);
	}
}   // namespace

#ifdef HAVE_UDEV

std::string getDeviceParentSyspath(const std::string& path)
{
	udev* context = udev_new();
	if (context == nullptr)
		return "";

	udev_enumerate* devices = udev_enumerate_new(context);
	udev_enumerate_add_match_subsystem(devices, "input");
	udev_enumerate_scan_devices(devices);
	const std::string file = Utils::FileSystem::getFileName(path);
	std::string found;
	for (udev_list_entry* item = udev_enumerate_get_list_entry(devices); item; item = udev_list_entry_get_next(item))
	{
		const char* name = udev_list_entry_get_name(item);
		if (Utils::FileSystem::getFileName(name) != file)
			continue;

		found = name;
		udev_device* device = udev_device_new_from_syspath(context, name);
		if (device != nullptr)
		{
			if (udev_device* parent = udev_device_get_parent_with_subsystem_devtype(device, "bluetooth", nullptr))
				found = udev_device_get_syspath(parent);
			else if (udev_device* usb = udev_device_get_parent_with_subsystem_devtype(device, "usb", nullptr))
				found = udev_device_get_syspath(usb);
			udev_device_unref(device);
		}
		break;
	}
	udev_unref(context);
	return found;
}
#endif

//end util functions

InputConfig::InputConfig(int deviceId, int deviceIndex, const std::string& deviceName, const std::string& deviceGUID, int deviceNbButtons, int deviceNbHats, int deviceNbAxes, const std::string& devicePath)
    : mInputs(es_core_input_config_new()), mDeviceId(deviceId), mDeviceIndex(deviceIndex), mDeviceName(deviceName), mDeviceGUID(deviceGUID), mDeviceNbButtons(deviceNbButtons), mDeviceNbHats(deviceNbHats), mDeviceNbAxes(deviceNbAxes), mDevicePath(devicePath)
{
	mBatteryLevel = -1;
	mIsWheel = false;
	mDeviceParentSysPath = "";
#ifdef HAVE_UDEV
	mIsWheel = isWheel(devicePath);
	mDeviceParentSysPath = getDeviceParentSyspath(devicePath);
	LOG(LogInfo) << "INFO: device syspath for " << devicePath << " is " << mDeviceParentSysPath << "\n";
#endif
}

InputConfig::~InputConfig()
{
	es_core_input_config_free(mInputs);
}

std::string Input::getHatDir(int val)
{
	return text(es_core_input_hat_direction(val));
}

std::string Input::string()
{
	std::string keyName;
	std::string cecName;
	if (type == TYPE_KEY)
	{
		const char* name = SDL_GetKeyName(static_cast<SDL_Keycode>(id));
		keyName = name != nullptr ? name : "";
	}
	else if (type == TYPE_CEC_BUTTON)
		cecName = getCECButtonName(id);

	const EsCoreInputValue value = coreValue(*this);
	std::string result;
	es_core_input_text(&value, view(keyName), view(cecName), &result, Utils::RustText::append);
	return result;
}

#ifdef HAVE_UDEV
bool InputConfig::isWheel(const std::string path)
{
	udev* context = udev_new();
	if (context == nullptr)
		return false;

	udev_enumerate* devices = udev_enumerate_new(context);
	udev_enumerate_add_match_property(devices, "ID_INPUT_WHEEL", "1");
	udev_enumerate_add_match_subsystem(devices, "input");
	udev_enumerate_scan_devices(devices);
	bool found = false;
	for (udev_list_entry* item = udev_enumerate_get_list_entry(devices); item; item = udev_list_entry_get_next(item))
	{
		udev_device* device = udev_device_new_from_syspath(context, udev_list_entry_get_name(item));
		const char* node = device != nullptr ? udev_device_get_devnode(device) : nullptr;
		if (node != nullptr && path == node)
			found = true;
		if (device != nullptr)
			udev_device_unref(device);
	}
	udev_unref(context);
	return found;
}
#endif

void InputConfig::clear()
{
	es_core_input_config_clear(mInputs);
}

bool InputConfig::isConfigured()
{
	return es_core_input_config_is_configured(mInputs);
}

void InputConfig::mapInput(const std::string& name, Input input)
{
	const EsCoreInputValue value = coreValue(input);
	es_core_input_config_map(mInputs, view(name), &value);
}

void InputConfig::unmapInput(const std::string& name)
{
	es_core_input_config_unmap(mInputs, view(name));
}

bool InputConfig::getInputByName(const std::string& name, Input* result)
{
	EsCoreInputValue value{};
	if (!es_core_input_config_get(mInputs, view(name), &value))
		return false;

	*result = coreInput(value);
	return true;
}

bool InputConfig::isMappedTo(const std::string& name, Input input, bool reversedAxis)
{
	const EsCoreInputValue value = coreValue(input);
	return es_core_input_config_is_mapped_to(mInputs, view(name), &value, reversedAxis);
}

bool InputConfig::isMappedLike(const std::string& name, Input input)
{
	const EsCoreInputValue value = coreValue(input);
	return es_core_input_config_is_mapped_like(mInputs, view(name), &value);
}

std::vector<std::string> InputConfig::getMappedTo(Input input)
{
	std::vector<std::string> maps;
	const EsCoreInputValue value = coreValue(input);
	es_core_input_config_mapped_to(mInputs, &value, &maps, Utils::RustText::addItem);
	return maps;
}

std::map<std::string, Input> InputConfig::getInputs() const
{
	std::map<std::string, Input> inputs;
	es_core_input_config_each(mInputs, &inputs, [](void* out, EsText name, const EsCoreInputValue* value) noexcept
	    { static_cast<std::map<std::string, Input>*>(out)->emplace(text(name), coreInput(*value)); });
	return inputs;
}

static char ABUTTON[2] = "a";
static char BBUTTON[2] = "b";

char* BUTTON_OK = ABUTTON;
char* BUTTON_BACK = BBUTTON;

// What a button is called in the help, in the menus or on its picture
static std::string buttonSign(const std::string& button, EsButtonSign sign)
{
#ifdef INVERTEDINPUTCONFIG
	const bool isASouth = es_core_button_is_a_south(Settings::getInstance()->getBool("InvertButtons"), true);
#else
	const bool isASouth = es_core_button_is_a_south(false, false);
#endif

	return text(es_button_sign(view(button), sign, isASouth));
}

std::string InputConfig::buttonLabel(const std::string& button)
{
	return buttonSign(button, ES_BUTTON_LABEL);
}

std::string InputConfig::buttonDisplayName(const std::string& button)
{
	return buttonSign(button, ES_BUTTON_PLACE);
}

std::string InputConfig::buttonImage(const std::string& button)
{
	return buttonSign(button, ES_BUTTON_PICTURE);
}

void InputConfig::AssignActionButtons()
{
#ifdef INVERTEDINPUTCONFIG
	const bool invertedBuild = true;
#else
	const bool invertedBuild = false;
#endif
	const EsCoreActionButtons buttons = es_core_action_buttons(Settings::getInstance()->getBool("InvertButtons"), invertedBuild);
	BUTTON_OK = buttons.ok == 'a' ? ABUTTON : BBUTTON;
	BUTTON_BACK = buttons.back == 'a' ? ABUTTON : BBUTTON;
}

std::string InputConfig::getSortDevicePath()
{
#ifdef HAVE_UDEV
	return text(es_core_sort_device_path(view(mDeviceParentSysPath), view(mDevicePath)));
#else
	return text(es_core_sort_device_path(view(""), view(mDevicePath)));
#endif
}
