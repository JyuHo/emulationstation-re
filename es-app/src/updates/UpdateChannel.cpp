#include "updates/UpdateChannel.h"

#include "Settings.h"
#include "es_rust_self_update.h"
#include "utils/RustText.h"

namespace selfupdate
{
	std::string channel()
	{
		std::string out;
		es_self_update_channel(Utils::RustText::view(Settings::getInstance()->getString("UpdateChannel")), &out, Utils::RustText::append);
		return out;
	}
}   // namespace selfupdate
