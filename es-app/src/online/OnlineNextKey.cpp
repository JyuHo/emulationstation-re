#include "online/OnlineNextKey.h"

#include "SystemConf.h"
#include "es_rust.h"
#include "online/OnlineKey.h"
#include "utils/RustText.h"

namespace
{
	// The friend code of the key to replace, a space, then the next key
	const char* const CONF_NEXT = "global.online.nextkey";
}   // namespace

std::string OnlineNextKey::of(const std::string& key)
{
	const std::string owner = OnlineKey::friendCode(key) + " ";
	const std::string kept = SystemConf::getInstance()->get(CONF_NEXT);
	if (kept.starts_with(owner))
		return kept.substr(owner.size());

	std::string next;
	es_online_new_key(&next, Utils::RustText::append);
	SystemConf::getInstance()->set(CONF_NEXT, owner + next);
	SystemConf::getInstance()->saveSystemConf();
	return next;
}

void OnlineNextKey::use(const std::string& next)
{
	SystemConf::getInstance()->set(CONF_NEXT, "");
	OnlineKey::change(next);   // writes the settings
}
