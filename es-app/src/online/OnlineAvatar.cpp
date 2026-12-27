#include "online/OnlineAvatar.h"

#include "LocaleES.h"

#include <algorithm>
#include <array>

namespace
{
	constexpr std::array FILES = { "ninja", "boxer", "karateka", "punk", "pirate", "monk", "wrestler", "robot", "alien", "skeleton", "cat", "knight" };
}   // namespace

std::string OnlineAvatar::name(size_t avatar)
{
	return FILES.at(avatar);
}

size_t OnlineAvatar::find(const std::string& name)
{
	const auto place = std::ranges::find(FILES, name);
	return place != FILES.cend() ? static_cast<size_t>(place - FILES.cbegin()) : 0;
}

std::string OnlineAvatar::file(const std::string& name)
{
	// only one of ours: this text becomes a path
	return std::ranges::contains(FILES, name) ? ":/online/" + name + ".png" : "";
}

std::vector<std::string> OnlineAvatar::labels()
{
	return { _("NINJA"), _("BOXER"), _("KARATEKA"), _("PUNK"), _("PIRATE"), _("MONK"), _("WRESTLER"), _("ROBOT"), _("ALIEN"), _("SKELETON"), _("CAT"), _("KNIGHT") };
}
