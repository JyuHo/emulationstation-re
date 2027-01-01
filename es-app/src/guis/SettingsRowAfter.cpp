// What follows a change of a value in the pages of the settings.
#include "guis/SettingsRow.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "InputConfig.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "guis/SettingsRowParts.h"
#include "guis/SettingsRowRomm.h"
#include "es_rust_ui_layout.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"

namespace
{
	void followEcoMode()
	{
		const EsUiEcoMode eco = es_ui_eco_mode(Settings::getInstance()->getBool("EcoMode"));
		Settings::setFpsLimit(eco.fpsLimit);
		Settings::getInstance()->setBool("VideoPreviews", eco.videoPreviews);
	}

	// The scripts that connect the guns again read the file
	void followGuns(void (ApiSystem::*replug)())
	{
		SystemConf::getInstance()->saveSystemConf();
		(ApiSystem::getInstance()->*replug)();
	}
}   // namespace

// Most of the values are read when they are needed, and nothing follows
void followSettingsChange(EsRowAfter after)
{
	switch (after)
	{
	case EsRowAfter::VerticalSync:
		Renderer::setSwapInterval();
		break;
	case EsRowAfter::EcoMode:
		followEcoMode();
		break;
	case EsRowAfter::Buttons:
		InputConfig::AssignActionButtons();
		break;
	case EsRowAfter::Names:
		SystemData::resetSettings();
		FileData::resetSettings();
		break;
	case EsRowAfter::FileCache:
		Utils::FileSystem::FileSystemCache::reset();
		break;
	case EsRowAfter::Delays:
		PowerSaver::updateTimeouts();
		break;
	case EsRowAfter::Wiimotes:
		followGuns(&ApiSystem::replugControllers_wiimotes);
		break;
	case EsRowAfter::SteamDeckGuns:
		followGuns(&ApiSystem::replugControllers_steamdeckguns);
		break;
	case EsRowAfter::RommMedias:
	case EsRowAfter::RommPlayTime:
	case EsRowAfter::RommSaves:
		followRommChange(after);
		break;
	default:
		followSoundChange(after);
		break;
	}
}
