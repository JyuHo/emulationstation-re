#include "online/OnlineKey.h"

#include "SystemConf.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	const char* const CONF_KEY = "global.online.key";
	const char* const CONF_NEXT = "global.online.nextkey";

	// Made the first time, then always the same
	std::string keep(const char* name)
	{
		std::string key = SystemConf::getInstance()->get(name);
		if (!OnlineKey::friendCode(key).empty())
			return key;
		key.clear();
		es_online_new_key(&key, append);
		SystemConf::getInstance()->set(name, key);
		return key;
	}
}   // namespace

std::string OnlineKey::own()
{
	return keep(CONF_KEY);
}

std::string OnlineKey::next()
{
	const std::string key = keep(CONF_NEXT);
	SystemConf::getInstance()->saveSystemConf();
	return key;
}

void OnlineKey::change(const std::string& key)
{
	SystemConf::getInstance()->set(CONF_KEY, key);
	SystemConf::getInstance()->set(CONF_NEXT, "");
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
