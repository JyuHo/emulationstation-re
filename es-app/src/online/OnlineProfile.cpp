#include "online/OnlineProfile.h"

#include "SystemConf.h"
#include "es_rust.h"
#include "online/OnlineAvatar.h"
#include "online/OnlineKey.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	const char* const CONF_NAME = "global.online.name";
	const char* const CONF_AVATAR = "global.online.avatar";
	const char* const CONF_COLOR = "global.online.color";
}   // namespace

std::optional<OnlineProfile> OnlineProfile::load()
{
	OnlineProfile profile;
	profile.name = cleanName(SystemConf::getInstance()->get(CONF_NAME));
	if (profile.name.empty())
		return std::nullopt;

	profile.avatar = OnlineAvatar::find(SystemConf::getInstance()->get(CONF_AVATAR));
	profile.color = es_online_profile_color(Utils::String::toInteger(SystemConf::getInstance()->get(CONF_COLOR)));
	profile.friendCode = OnlineKey::friendCode(OnlineKey::own());
	return profile;
}

OnlineProfile OnlineProfile::create()
{
	OnlineProfile profile;
	profile.name = cleanName(SystemConf::getInstance()->get("global.netplay.nickname"));
	profile.friendCode = OnlineKey::friendCode(OnlineKey::own());
	return profile;
}

void OnlineProfile::save() const
{
	SystemConf* conf = SystemConf::getInstance();
	conf->set(CONF_NAME, name);
	conf->set(CONF_AVATAR, OnlineAvatar::name(avatar));
	conf->set(CONF_COLOR, std::to_string(color));
	conf->saveSystemConf();
}

void OnlineProfile::erase()
{
	for (const char* name : { CONF_NAME, CONF_AVATAR, CONF_COLOR })
		SystemConf::getInstance()->set(name, "");
	OnlineKey::change("");   // writes the settings
}

std::string OnlineProfile::avatarFile() const
{
	return OnlineAvatar::file(OnlineAvatar::name(avatar));
}

unsigned int OnlineProfile::background() const
{
	return es_online_profile_background(color);
}

size_t OnlineProfile::colorCount()
{
	return es_online_profile_color_count();
}

std::string OnlineProfile::cleanName(const std::string& typed)
{
	std::string name;
	es_online_name(view(typed), &name, append);
	return name;
}
