#include "Window.h"

#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include <algorithm>
#include <iomanip>
#include "guis/GuiInfoPopup.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "AudioManager.h"
#include <SDL3/SDL_events.h>
#include "ThemeData.h"
#include <mutex>
#include "components/AsyncNotificationComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "guis/GuiMsgBox.h"
#include "components/VolumeInfoComponent.h"
#include "Splash.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include "PowerSaver.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "utils/StringUtil.h"

// Builds the help bar prompt list, merging duplicate symbols and combining
// the dpad directions into the compact representation used by the theme.
// The previous grid is kept until the new one is ready to avoid flicker.
void Window::setHelpPrompts(const std::vector<HelpPrompt>& prompts, const HelpStyle& style)
{
	// Keep a temporary reference to the previous grid.
	// It avoids unloading/reloading images if they are the same, and avoids flickerings
	auto oldGrid = mHelp->getGrid();

	mHelp->clearPrompts();
	mHelp->setStyle(style);

	mClockElapsed = -1;

	std::vector<EsHelpPrompt> list;
	for (const auto& prompt : prompts)
		list.push_back({ Utils::RustText::view(prompt.first), Utils::RustText::view(prompt.second) });

	// The prompts to show, in their order: [dpad_all] [dpad_u/d] [dpad_l/r] [a/b/x/y/l/r] [start/select] from the end
	struct Shown
	{
		const std::vector<HelpPrompt>& from;
		std::vector<HelpPrompt> prompts;
	};
	Shown shown = { prompts, {} };
	es_window_help({ list.data(), list.size() }, Utils::RustText::view(BUTTON_OK), Utils::RustText::view(BUTTON_BACK), &shown, [](void* out, size_t place, EsText button)
	    {
		auto& current = *static_cast<Shown*>(out);
		const HelpPrompt& prompt = current.from[place];
		current.prompts.emplace_back(Utils::RustText::text(button), prompt.second, prompt.action); });

	mHelp->setPrompts(shown.prompts);
}
