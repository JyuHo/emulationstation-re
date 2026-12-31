// What is true of ES and of the machine: Rust tells the entries of the main menu from it
// (rust/es-utils/src/option_menus/main.rs).
#include "guis/GuiMenuInternal.h"

#include "es_rust_option_menus.h"
#include "es_rust_ui_finish.h"
#include "utils/RustText.h"

namespace
{
	bool hasScript(ApiSystem::ScriptId script)
	{
		return ApiSystem::getInstance()->isScriptingSupported(script);
	}

	bool hasAchievements()
	{
		if (!hasScript(ApiSystem::RETROACHIVEMENTS))
			return false;
		const std::string username = SystemConf::getInstance()->get("global.retroachievements.username");
		return es_main_achievements(true, SystemConf::getInstance()->getBool("global.retroachievements"), Settings::getInstance()->getBool("RetroachievementsMenuitem"),
		    Utils::RustText::view(username));
	}

	bool hasKodi()
	{
#ifdef _ENABLE_KODI_
		const bool enabled = SystemConf::getInstance()->getBool("kodi.enabled", true);
		return es_main_kodi(enabled, enabled && hasScript(ApiSystem::KODI));
#else
		return false;
#endif
	}

	// A system with several emulators, or an emulator with several cores
	bool hasEmulatorChoice(SystemData* system)
	{
		if (system->isCollection())
			return es_main_emulator_choice(true, 0, 0);
		const auto& emulators = system->getEmulators();
		if (emulators.empty())
			return es_main_emulator_choice(false, 0, 0);
		return es_main_emulator_choice(false, emulators.size(), emulators.front().cores.size());
	}
}   // namespace

uint32_t GuiMenu::facts()
{
	const auto settings = Settings::getInstance();
	const auto mode = UIModeController::getInstance();
	const auto& systems = SystemData::sSystemVector;
	const bool kodi = hasKodi();
	const bool achievements = hasAchievements();
	const bool online = settings->getBool("OnlineMenuitem");
	const bool full = !mode->isUIModeKid() && !mode->isUIModeKiosk();
	const bool gameSettings = hasScript(ApiSystem::GAMESETTINGS);
	const bool emulators = std::any_of(systems.cbegin(), systems.cend(), hasEmulatorChoice);
	const bool themes = hasScript(ApiSystem::THEMESDOWNLOADER);
	const bool canUnlock = !settings->getBool("ForceKiosk") && !settings->getBool("ForceKid");
	return es_main_facts(kodi, achievements, online, full, gameSettings, emulators, themes, canUnlock);
}
