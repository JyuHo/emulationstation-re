#include "updates/UpdateChannel.h"

#include "Settings.h"

namespace selfupdate
{
	std::string channel()
	{
		return Settings::getInstance()->getString("UpdateChannel") == "beta" ? "beta" : "stable";
	}
}   // namespace selfupdate
