// Callbacks used by the storage request state machine to translate its texts and to
// receive the texts it returns.
#include "WindowStorageSupport.h"

#include "LocaleES.h"

#include <utility>

namespace storage_support
{
	void sayText(void*, EsStorageMessage message, void* out, EsAppend append) noexcept
	{
		// gettext looks the strings up once, after the locale is loaded at startup.
		static const std::string kTexts[] = {
			_("GAME DRIVE DETECTED"),
			_("DEVICE"),
			_("MODEL"),
			_("SIZE"),
			_("MOUNT"),
			_("Merge games from this drive partition now?"),
			_("(This will also apply on future boots)"),
			_("NEW DRIVE DETECTED"),
			_("Format and prepare this drive for game storage?"),
			_("(ALL EXISTING DATA WILL BE ERASED)"),
			_("N/A"),
			_("NO, IGNORE THIS TIME"),
			_("NO, IGNORE FOREVER"),
			_("YES, MERGE DRIVE"),
			_("YES"),
			_("NO"),
			_("YES, FORMAT & MERGE"),
			_("NO, IGNORE"),
			_("ARE YOU SURE?"),
			_("MERGE FAILED"),
			_("FORMAT FAILED"),
			_("Please check the logs."),
			_("OK"),
			_("Merge requested... Please wait."),
			_("Starting format process..."),
			_("Adding drive to ignore list..."),
			_("Reloaded the games list..."),
		};
		const std::string& words = kTexts[static_cast<size_t>(message)];
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	void collectText(void* out, EsStorageField field, size_t index, EsText text) noexcept
	{
		auto& texts = *static_cast<ReplyTexts*>(out);
		std::string value;
		if (text.length != 0)
			value.assign(reinterpret_cast<const char*>(text.data), text.length);

		switch (field)
		{
		case EsStorageField::Message:
			texts.message = std::move(value);
			break;
		case EsStorageField::Notification:
			texts.notification = std::move(value);
			break;
		case EsStorageField::Button:
			if (index < 3)
				texts.buttons[index] = std::move(value);
			break;
		case EsStorageField::MountPoint:
			texts.mountPoint = std::move(value);
			break;
		case EsStorageField::DeviceName:
			texts.deviceName = std::move(value);
			break;
		case EsStorageField::UniqueId:
			texts.uniqueId = std::move(value);
			break;
		}
	}
}   // namespace storage_support
