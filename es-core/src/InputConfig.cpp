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
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/XmlNode.h"

#ifdef HAVE_UDEV
#include <libudev.h>
#include "utils/FileSystemUtil.h"
#endif

using Utils::RustText::text;
using Utils::RustText::view;

// some util functions
std::string toLower(std::string str)
{
	for(unsigned int i = 0; i < str.length(); i++)
	{
		str[i] = (char)tolower(str[i]);
	}

	return str;
}

#ifdef HAVE_UDEV

std::string getDeviceParentSyspath(const std::string& path) {
  struct udev *udev;
  struct udev_list_entry *devs = NULL;
  struct udev_list_entry *item = NULL;
  std::string res;

  udev = udev_new();
  if (udev != NULL)
    {
      struct udev_enumerate *enumerate = udev_enumerate_new(udev);
      udev_enumerate_add_match_subsystem(enumerate, "input");
      udev_enumerate_scan_devices(enumerate);
      devs = udev_enumerate_get_list_entry(enumerate);

      for (item = devs; item; item = udev_list_entry_get_next(item)) {
	  const char *name = udev_list_entry_get_name(item);
	  if(Utils::FileSystem::getFileName(name) == Utils::FileSystem::getFileName(path)) {

	    struct udev_device* ud = udev_device_new_from_syspath(udev, name);
	    if(ud != NULL) {
	      // have a bluetooth parent ?
	      udev_device* bt_parent = udev_device_get_parent_with_subsystem_devtype(ud, "bluetooth", NULL);
	      if(bt_parent != NULL) {
		const char *bt_parent_sysname = udev_device_get_syspath(bt_parent);
		res = bt_parent_sysname;
		udev_device_unref(ud);
		udev_unref(udev);
		return res;
	      }

	      // have a usb parent ?
	      udev_device* usb_parent = udev_device_get_parent_with_subsystem_devtype(ud, "usb", NULL);
	      if(usb_parent != NULL) {
		const char *usb_parent_sysname = udev_device_get_syspath(usb_parent);
		res = usb_parent_sysname;
		udev_device_unref(ud);
		udev_unref(udev);
		return res;
	      }
	      udev_device_unref(ud);
	    }

	    // fallback (should not happen) ; return the device path
	    res = name;
	    udev_unref(udev);
	    return name;
	  }
	}
      udev_unref(udev);
    }
  return "";
}

#endif

//end util functions

InputConfig::InputConfig(int deviceId, int deviceIndex, const std::string& deviceName, const std::string& deviceGUID, int deviceNbButtons, int deviceNbHats, int deviceNbAxes, const std::string& devicePath) 
	: mDeviceId(deviceId), mDeviceIndex(deviceIndex), mDeviceName(deviceName), mDeviceGUID(deviceGUID), mDeviceNbButtons(deviceNbButtons), mDeviceNbHats(deviceNbHats), mDeviceNbAxes(deviceNbAxes), mDevicePath(devicePath)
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

#ifdef HAVE_UDEV
bool InputConfig::isWheel(const std::string path) {
	struct udev *udev;
	struct udev_list_entry *devs = NULL;
	struct udev_list_entry *item = NULL;
	bool res = false;

	udev = udev_new();
	if (udev != NULL)
	  {
	    struct udev_enumerate *enumerate = udev_enumerate_new(udev);
	    udev_enumerate_add_match_property(enumerate, "ID_INPUT_WHEEL", "1");
	    udev_enumerate_add_match_subsystem(enumerate, "input");
	    udev_enumerate_scan_devices(enumerate);
	    devs = udev_enumerate_get_list_entry(enumerate);

	    for (item = devs; item; item = udev_list_entry_get_next(item))
	      {
	    	const char *name = udev_list_entry_get_name(item);
	    	struct udev_device *dev = udev_device_new_from_syspath(udev, name);

		const char* devnode;
	    	devnode = udev_device_get_devnode(dev);
	    	if (devnode != NULL) {
		  std::string strdevnode = devnode;
		  if(strdevnode == path) {
		    res = true;
		  }
	    	}
	    	udev_device_unref(dev);
	      }
	    udev_unref(udev);
	  }
	return res;
}
#endif

void InputConfig::clear()
{
	mNameMap.clear();
}

bool InputConfig::isConfigured()
{
	return mNameMap.size() > 0;
}

void InputConfig::mapInput(const std::string& name, Input input)
{
	mNameMap[toLower(name)] = input;
}

void InputConfig::unmapInput(const std::string& name)
{
	auto it = mNameMap.find(toLower(name));
	if(it != mNameMap.cend())
		mNameMap.erase(it);
}

bool InputConfig::getInputByName(const std::string& name, Input* result)
{
	auto it = mNameMap.find(toLower(name));
	if(it != mNameMap.cend())
	{
		*result = it->second;
		return true;
	}

	return false;
}

// Whether "used" is the input "mapped"
static bool isSameInput(const Input& mapped, const Input& used)
{
	const EsInput first = { mapped.type, mapped.id, mapped.value };
	const EsInput second = { used.type, used.id, used.value };
	return mapped.configured && es_input_is(&first, &second);
}

bool InputConfig::isMappedTo(const std::string& name, Input input, bool reversedAxis)
{
	Input comp;
	if (!getInputByName(name, &comp))
		return false;

	if (reversedAxis)
		comp.value *= -1;

	return isSameInput(comp, input);
}

bool InputConfig::isMappedLike(const std::string& name, Input input)
{
	if (isMappedTo(name, input))
		return true;

	// The left stick does the same as the directions of the pad
	bool isReversed = false;
	const EsText stick = es_input_stick(view(name), &isReversed);
	return stick.length > 0 && isMappedTo(text(stick), input, isReversed);
}

std::vector<std::string> InputConfig::getMappedTo(Input input)
{
	std::vector<std::string> maps;

	for (const auto& [name, mapped] : mNameMap)
		if (mapped.device == input.device && isSameInput(mapped, input))
			maps.push_back(name);

	return maps;
}

void InputConfig::loadFromXML(const Utils::Xml::Node& node)
{
	clear();

	for (const auto& input : node.children("input"))
	{
		std::string name = input.attribute("name");
		std::string type = input.attribute("type");
		InputType typeEnum = static_cast<InputType>(es_input_kind_number(view(type)));

		if(typeEnum == TYPE_COUNT)
		{
			LOG(LogError) << "InputConfig load error - input of type \"" << type << "\" is invalid! Skipping input \"" << name << "\".\n";
			continue;
		}

		int id = input.integerAttribute("id");
		int value = input.integerAttribute("value");

		if(value == 0)
			LOG(LogWarning) << "WARNING: InputConfig value is 0 for " << type << " " << id << "!\n";

		mNameMap[toLower(name)] = Input(mDeviceId, typeEnum, id, value, true);
	}
}

void InputConfig::writeToXML(Utils::Xml::Node& parent)
{
	Utils::Xml::Node cfg = parent.appendChild("inputConfig");

	if(mDeviceId == DEVICE_KEYBOARD)
	{
		cfg.addAttribute("type", "keyboard");
		cfg.addAttribute("deviceName", "Keyboard");
	}
	else if(mDeviceId == DEVICE_CEC)
	{
		cfg.addAttribute("type", "cec");
		cfg.addAttribute("deviceName", "CEC");
	}
	else
	{
		cfg.addAttribute("type", "joystick");
		cfg.addAttribute("deviceName", mDeviceName);
	}

	cfg.addAttribute("deviceGUID", mDeviceGUID);

	typedef std::map<std::string, Input>::const_iterator it_type;
	for(it_type iterator = mNameMap.cbegin(); iterator != mNameMap.cend(); iterator++)
	{
		if(!iterator->second.configured)
			continue;

		Utils::Xml::Node input = cfg.appendChild("input");
		input.addAttribute("name", iterator->first);
		input.addAttribute("type", text(es_input_kind_name(iterator->second.type)));
		input.addAttribute("id", std::to_string(iterator->second.id));
		input.addAttribute("value", std::to_string(iterator->second.value));
	}
}

static char ABUTTON[2] = "a";
static char BBUTTON[2] = "b";

char* BUTTON_OK = ABUTTON;
char* BUTTON_BACK = BBUTTON;

// What a button is called in the help, in the menus or on its picture
static std::string buttonSign(const std::string& button, EsButtonSign sign)
{
#ifdef INVERTEDINPUTCONFIG
	const bool isASouth = !Settings::getInstance()->getBool("InvertButtons");
#else
	const bool isASouth = false;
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
	bool invertButtons = Settings::getInstance()->getBool("InvertButtons");
	
#ifdef INVERTEDINPUTCONFIG
	BUTTON_OK = invertButtons ? BBUTTON : ABUTTON;
	BUTTON_BACK = invertButtons ? ABUTTON : BBUTTON;
#else
	BUTTON_OK = invertButtons ? ABUTTON : BBUTTON;
	BUTTON_BACK = invertButtons ? BBUTTON : ABUTTON;
#endif
}

std::string InputConfig::getSortDevicePath()
{

#ifdef HAVE_UDEV
	if (!mDeviceParentSysPath.empty()) return mDeviceParentSysPath;
#endif

	return mDevicePath;
}

