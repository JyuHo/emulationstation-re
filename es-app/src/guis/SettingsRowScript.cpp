// The rows of the settings that depend on a script of the system.
#include "guis/SettingsRowParts.h"

#include "ApiSystem.h"

namespace
{
	// The rows that a script of the system makes possible, or useless
	struct ScriptNeed
	{
		EsSettingsNeedKind kind;
		ApiSystem::ScriptId script;
		bool isWanted;
	};

	constexpr ScriptNeed SCRIPTS[] = {
		{ EsSettingsNeedKind::BiosScript, ApiSystem::BIOSINFORMATION, true },
		{ EsSettingsNeedKind::GameSettingsScript, ApiSystem::GAMESETTINGS, true },
		{ EsSettingsNeedKind::NoGameSettingsScript, ApiSystem::GAMESETTINGS, false },
		{ EsSettingsNeedKind::DecorationsScript, ApiSystem::DECORATIONS, true },
		{ EsSettingsNeedKind::SuspendScript, ApiSystem::SUSPEND, true },
		{ EsSettingsNeedKind::NoSuspendScript, ApiSystem::SUSPEND, false },
		{ EsSettingsNeedKind::ResolutionScript, ApiSystem::RESOLUTION, true },
		{ EsSettingsNeedKind::ThemesScript, ApiSystem::THEMESDOWNLOADER, true },
	};
}   // namespace

// false for what is not a script: only the page can answer
bool hasSettingsScript(EsSettingsNeedKind kind)
{
	for (const auto& row : SCRIPTS)
		if (row.kind == kind)
			return ApiSystem::getInstance()->isScriptingSupported(row.script) == row.isWanted;
	return false;
}
