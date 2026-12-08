#pragma once

#include "LocaleES.h"
#include "romm/RommConfig.h"

#include <string>

// Account label shared by the server section and the account section.
inline std::string rommAccountText(const Romm::RommConfig& config)
{
	if (!config.isPaired())
		return _("NOT PAIRED");

	return config.username.empty() ? _("PAIRED") : _("PAIRED AS") + " " + config.username;
}
