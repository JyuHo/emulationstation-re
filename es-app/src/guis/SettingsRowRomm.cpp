#include "guis/SettingsRowRomm.h"

#include "SystemConf.h"
#include "romm/RommConfig.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"

void followRommChange(EsRowAfter after)
{
	const auto isOn = [](const char* setting)
	{ return SystemConf::getInstance()->getBool(setting, false); };

	if (after == EsRowAfter::RommMedias && Romm::RommConfig::load().isUsable())
		Romm::RommSync::requestSync(false);
	else if (after == EsRowAfter::RommPlayTime && isOn(Romm::CONF_PLAYSESSIONS))
		Romm::RommPlaySessions::flushAsync();
	else if (after == EsRowAfter::RommSaves && isOn(Romm::CONF_SYNCSAVES))
		Romm::RommSaves::syncAllAsync();
}
