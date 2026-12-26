// The parts of the pages that rust/es-utils/src/settings_page.rs describes: what their rows need, and what follows a change.
#include "guis/GuiSettings.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "InputConfig.h"
#include "Settings.h"
#include "SystemData.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"

namespace
{
	bool has(void* /*context*/, EsSettingsNeed need)
	{
		switch (need)
		{
		case EsSettingsNeed::Battery:
			return Utils::Platform::queryBatteryInformation().hasBattery;
		case EsSettingsNeed::BiosScript:
			return ApiSystem::getInstance()->isScriptingSupported(ApiSystem::BIOSINFORMATION);
		case EsSettingsNeed::GameSettingsScript:
			return ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS);
		case EsSettingsNeed::Computer:
#if defined(__x86_64__)
			return true;
#else
			return false;
#endif
		default:
			return true;
		}
	}

	void follow(EsRowAfter after)
	{
		switch (after)
		{
		case EsRowAfter::VerticalSync:
			Renderer::setSwapInterval();
			break;
		case EsRowAfter::EcoMode:
		{
			const bool isEco = Settings::getInstance()->getBool("EcoMode");
			Settings::setFpsLimit(isEco ? 30 : 0);
			Settings::getInstance()->setBool("VideoPreviews", !isEco);
			break;
		}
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
		case EsRowAfter::Nothing:
			break;
		}
	}
}   // namespace

// "marks": EsRowMarks, that the page reads when it closes
void GuiSettings::onValueChanged(EsRowAfter after, uint8_t marks)
{
	follow(after);

	if (marks & ES_ROW_RELOAD_ALL)
		setVariable("reloadAll", true);
	if (marks & ES_ROW_RELOAD_COLLECTIONS)
		setVariable("reloadCollections", true);
	if (marks & ES_ROW_RELOAD_GAMES)
		setVariable("reloadGames", true);
	if (marks & ES_ROW_REBOOT)
		setVariable("reboot", true);
}

void GuiSettings::addPart(EsSettingsPart part, const std::function<void(EsRowAction)>& open)
{
	struct Page
	{
		GuiSettings* settings;
		const std::function<void(EsRowAction)>& open;
	} page = { this, open };

	es_settings_rows(part, &page, has, [](void* context, const EsSettingsRow* row)
	    {
		const Page* page = static_cast<Page*>(context);
		page->settings->addPartRow(*row, page->open); });
}
