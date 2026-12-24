#include "online/OnlineProfile.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <array>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	const char* const CONF_NAME = "global.online.name";
	const char* const CONF_AVATAR = "global.online.avatar";
	const char* const CONF_COLOR = "global.online.color";
	const char* const CONF_KEY = "global.online.key";

	// The files of resources/online. Their names are kept in the settings: the order can change
	constexpr std::array FILES = { "ninja", "boxer", "karateka", "punk", "pirate", "monk", "wrestler", "robot", "alien", "skeleton", "cat", "knight" };
	constexpr std::array COLORS = { 0x4F74EEFFU, 0xE23B43FFU, 0x1FA89AFFU, 0xF2B84BFFU, 0x8A4FD0FFU, 0x5C6275FFU };

	std::string codeOf(const std::string& key)
	{
		std::string code;
		es_online_code(view(key), &code, append);
		return code;
	}

	// The key of this computer. It is made once, or the friend code would change
	std::string ownKey()
	{
		std::string key = SystemConf::getInstance()->get(CONF_KEY);
		if (!codeOf(key).empty())
			return key;
		key.clear();
		es_online_new_key(&key, append);
		SystemConf::getInstance()->set(CONF_KEY, key);
		return key;
	}
}   // namespace

std::optional<OnlineProfile> OnlineProfile::load()
{
	OnlineProfile profile;
	profile.name = cleanName(SystemConf::getInstance()->get(CONF_NAME));
	if (profile.name.empty())
		return std::nullopt;

	const auto file = std::ranges::find(FILES, SystemConf::getInstance()->get(CONF_AVATAR));
	profile.avatar = file != FILES.cend() ? static_cast<size_t>(file - FILES.cbegin()) : 0;
	const int color = Utils::String::toInteger(SystemConf::getInstance()->get(CONF_COLOR));
	profile.color = static_cast<size_t>(std::clamp(color, 0, static_cast<int>(COLORS.size()) - 1));
	profile.friendCode = codeOf(ownKey());
	return profile;
}

OnlineProfile OnlineProfile::create()
{
	OnlineProfile profile;
	profile.name = cleanName(SystemConf::getInstance()->get("global.netplay.nickname"));
	profile.friendCode = codeOf(ownKey());
	return profile;
}

void OnlineProfile::save() const
{
	SystemConf* conf = SystemConf::getInstance();
	conf->set(CONF_NAME, name);
	conf->set(CONF_AVATAR, FILES.at(avatar));
	conf->set(CONF_COLOR, std::to_string(color));
	conf->saveSystemConf();
}

std::string OnlineProfile::avatarFile() const
{
	return std::string(":/online/") + FILES.at(avatar) + ".png";
}

unsigned int OnlineProfile::background() const
{
	return COLORS.at(color);
}

std::vector<std::string> OnlineProfile::avatars()
{
	return { _("NINJA"), _("BOXER"), _("KARATEKA"), _("PUNK"), _("PIRATE"), _("MONK"), _("WRESTLER"), _("ROBOT"), _("ALIEN"), _("SKELETON"), _("CAT"), _("KNIGHT") };
}

size_t OnlineProfile::colorCount()
{
	return COLORS.size();
}

std::string OnlineProfile::cleanName(const std::string& typed)
{
	std::string name;
	es_online_name(view(typed), &name, append);
	return name;
}
