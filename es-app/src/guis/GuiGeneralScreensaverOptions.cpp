#include "guis/GuiGeneralScreensaverOptions.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"

// Rust describes the rows: rust/es-utils/src/settings_page/screensaver.rs. Some of them depend on the value of another
// one, and the page is made again when it changes.
GuiGeneralScreensaverOptions::GuiGeneralScreensaverOptions(Window* window, const std::string& chosen)
    : GuiSettings(window, _("SCREENSAVER SETTINGS"))
{
	const SettingsPartLinks links = {
		.reopen = [this, window](const std::string& key)
		{ replaceWith([window, key]
		      { window->pushGui(new GuiGeneralScreensaverOptions(window, key)); }); },
		.chosen = chosen,
	};
	addPart(EsSettingsPart::Screensaver, links);

	const std::string type = Settings::getInstance()->getString("ScreenSaverBehavior");
	if (type == "random video")
		addPart(EsSettingsPart::ScreensaverVideo, links);
	else if (type == "slideshow")
		addPart(EsSettingsPart::ScreensaverSlideshow, links);
}
