#include "guis/GuiMenuInternal.h"

// Default global emulation options and the AI translation page.
//
// Rust describes the rows (rust/es-utils/src/settings_page/emulation.rs). They write the global.* keys that every system
// inherits unless a per-system or per-game page overrides them. Rows already provided by a loaded custom feature are
// skipped, so the definition files stay the single source of truth for their own options.

static const char* const GLOBAL = "global";

void GuiMenuPages::addGameDefaultRow(GuiSettings* s, EsRowAction action)
{
	switch (action)
	{
	case EsRowAction::VideoMode:
		addVideoModeOption(mWindow, s, GLOBAL);
		break;
	case EsRowAction::Shaders:
		addShaderOption(mWindow, s, GLOBAL);
		break;
	case EsRowAction::VideoFilters:
		addVideoFilterOption(mWindow, s, GLOBAL);
		break;
	case EsRowAction::Decorations:
	{
		const auto sets = GuiMenu::getDecorationsSets(ViewController::get()->getSelectedSystem());
		if (!sets.empty())
			addDecorationSetOptionListComponent(mWindow, s, sets);
		break;
	}
	case EsRowAction::Latency:
		openLatencyReductionConfiguration(mWindow, GLOBAL);
		break;
	case EsRowAction::Translation:
		openTranslationSettings();
		break;
	default:
		break;
	}
}

void GuiMenuPages::addGameDefaultSettings(GuiSettings* s)
{
	s->addPart(EsSettingsPart::Defaults, { .open = [this, s](EsRowAction action)
	                                         { addGameDefaultRow(s, action); },
	                                         .prefix = GLOBAL });
}

void GuiMenuPages::openTranslationSettings()
{
	auto s = new GuiSettings(mWindow, _("AI GAME TRANSLATION").c_str());
	s->addPart(EsSettingsPart::Translation, { .open = [s](EsRowAction)
	                                            { s->addInputTextConfigRow(_("AI TRANSLATION SERVICE URL"), "global.ai_service_url", false); },
	                                            .prefix = GLOBAL });
	mWindow->pushGui(s);
}
