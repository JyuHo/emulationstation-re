#include "online/OnlineKey.h"

#include "SystemConf.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	const char* const CONF_KEY = "global.online.key";
}   // namespace

std::string OnlineKey::own()
{
	std::string key = SystemConf::getInstance()->get(CONF_KEY);
	if (!friendCode(key).empty())
		return key;
	// it is made once, or the friend code would change
	key.clear();
	es_online_new_key(&key, append);
	SystemConf::getInstance()->set(CONF_KEY, key);
	return key;
}

void OnlineKey::change(const std::string& key)
{
	SystemConf::getInstance()->set(CONF_KEY, key);
	SystemConf::getInstance()->saveSystemConf();
}

std::string OnlineKey::clean(const std::string& typed)
{
	std::string key;
	es_online_read_key(view(typed), &key, append);
	return key;
}

std::string OnlineKey::friendCode(const std::string& key)
{
	std::string code;
	es_online_code(view(key), &code, append);
	return code;
}
