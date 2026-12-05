#include "guis/GuiKeyboardtopadsKeyStore.h"

namespace KeyboardtopadKeys
{
	// A key name may only be assigned once across all devices. Changing the
	// value of an existing key on the target device also needs a page reload,
	// because the previous binding is erased by the new one.
	bool removeFromOtherDevices(std::vector<KeyboardtopadDevice>& devices, KeyboardtopadDevice* target,
	    const std::string& key, const std::string& value, bool& needReload)
	{
		bool removed = false;

		for (KeyboardtopadDevice& device : devices)
		{
			std::vector<int> toErase;
			const bool sameDevice = &device == target;

			for (unsigned int i = 0; i < device.keys.size(); ++i)
			{
				KeyboardtopadKey& deviceKey = device.keys[i];
				if (deviceKey.name != key && !(sameDevice && deviceKey.value == value))
					continue;

				if (sameDevice)
				{
					if (deviceKey.value != value)
						needReload = true;
				}
				else
					toErase.push_back(static_cast<int>(i));
			}

			for (auto it = toErase.rbegin(); it != toErase.rend(); ++it)
			{
				device.keys.erase(device.keys.begin() + *it);
				removed = true;
			}
		}

		return removed;
	}

	void remove(KeyboardtopadDevice* device, const std::string& value)
	{
		for (unsigned int i = 0; i < device->keys.size(); ++i)
		{
			if (device->keys[i].value == value)
			{
				device->keys.erase(device->keys.begin() + i);
				return;
			}
		}
	}

	void assign(KeyboardtopadDevice* device, const std::string& key, const std::string& value)
	{
		for (KeyboardtopadKey& deviceKey : device->keys)
		{
			if (deviceKey.name == key)
			{
				deviceKey.value = value;
				return;
			}
		}

		KeyboardtopadKey created;
		created.name = key;
		created.value = value;
		device->keys.push_back(created);
	}
}   // namespace KeyboardtopadKeys
