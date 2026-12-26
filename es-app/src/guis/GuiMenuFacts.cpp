// What is true of ES and of the machine: Rust tells the entries of the main menu from it
// (rust/es-utils/src/option_menus/main.rs).
#include "guis/GuiMenuInternal.h"

#include "es_rust_option_menus.h"

namespace
{
	bool hasScript(ApiSystem::ScriptId script)
	{
		return ApiSystem::getInstance()->isScriptingSupported(script);
	}

	bool hasAchievements()
	{
		return hasScript(ApiSystem::RETROACHIVEMENTS) && SystemConf::getInstance()->getBool("global.retroachievements") &&
		    Settings::getInstance()->getBool("RetroachievementsMenuitem") && !SystemConf::getInstance()->get("global.retroachievements.username").empty();
	}

	bool hasKodi()
	{
#ifdef _ENABLE_KODI_
		return SystemConf::getInstance()->getBool("kodi.enabled", true) && hasScript(ApiSystem::KODI);
#else
		return false;
#endif
	}

	// A system with several emulators, or an emulator with several cores
	bool hasEmulatorChoice(SystemData* system)
	{
		const auto& emulators = system->getEmulators();
		return !system->isCollection() && !emulators.empty() && (emulators.size() > 1 || emulators.front().cores.size() > 1);
	}
}   // namespace

uint32_t GuiMenu::facts()
{
	const auto settings = Settings::getInstance();
	const auto mode = UIModeController::getInstance();
	const auto& systems = SystemData::sSystemVector;
	const std::pair<uint32_t, bool> facts[] = {
		{ ES_MAIN_KODI, hasKodi() },
		{ ES_MAIN_ACHIEVEMENTS, hasAchievements() },
		{ ES_MAIN_ONLINE, settings->getBool("OnlineMenuitem") },
		{ ES_MAIN_FULL, !mode->isUIModeKid() && !mode->isUIModeKiosk() },
		{ ES_MAIN_GAME_SETTINGS, hasScript(ApiSystem::GAMESETTINGS) },
		{ ES_MAIN_EMULATORS, std::any_of(systems.cbegin(), systems.cend(), hasEmulatorChoice) },
		{ ES_MAIN_THEMES, hasScript(ApiSystem::THEMESDOWNLOADER) },
		{ ES_MAIN_CAN_UNLOCK, !settings->getBool("ForceKiosk") && !settings->getBool("ForceKid") },
	};
	uint32_t result = 0;
	for (const auto& [fact, isTrue] : facts)
		result |= isTrue ? fact : 0;
	return result;
}
