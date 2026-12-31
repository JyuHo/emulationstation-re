#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "Log.h"
#include "es_rust_ui_more.h"

#include <SDL3/SDL_keycode.h>

namespace
{
	// A/B seemed to reach the game instead of this panel on RetroArch; the debug log
	// shows whether the press arrives here and which action it is mapped to.
	void logInput(InputConfig* config, Input input)
	{
		std::string mapped;
		for (const std::string& name : config->getMappedTo(input))
			mapped += (mapped.empty() ? "" : ", ") + name;
		LOG(LogDebug) << "ControlCenter input: " << input.string() << " -> " << (mapped.empty() ? "(unmapped)" : mapped);
	}

	EsPanelKey panelKey(InputConfig* config, Input input)
	{
		EsControlCenterKeyMap keys = {};
		keys.isEscape = input.type == TYPE_KEY && input.id == SDLK_ESCAPE;
		keys.up = config->isMappedLike("up", input);
		keys.down = config->isMappedLike("down", input);
		keys.left = config->isMappedLike("left", input);
		keys.right = config->isMappedLike("right", input);
		keys.a = config->isMappedTo("a", input);
		keys.start = config->isMappedTo("start", input);
		keys.y = config->isMappedTo("y", input);
		keys.b = config->isMappedTo("b", input);
		keys.select = config->isMappedTo("select", input);
		return es_control_center_panel_key(&keys);
	}
}   // namespace

bool GuiControlCenter::input(InputConfig* config, Input input)
{
	// The panel holds the pads while it has the focus: hotkey + start still quits the game.
	if (config->isMappedTo("hotkey", input))
	{
		mHotkeyDown = input.value != 0;
		return true;
	}
	if (input.value == 0)
		return true;

	const bool isQuit = mHotkeyDown && config->isMappedTo("start", input);
	if (!isQuit)
		logInput(config, input);

	const EsPanelAnswer answer = es_panel_press(&mPanel, isQuit ? EsPanelKey::QuitGame : panelKey(config, input));
	act(answer);
	return answer.isUsed;
}

void GuiControlCenter::act(const EsPanelAnswer& answer)
{
	switch (answer.effect)
	{
	case EsPanelEffect::Volume:
		mActions.volume(answer.value);
		break;
	case EsPanelEffect::Quit:
		mActions.quit();
		break;
	case EsPanelEffect::LoadState:
		mActions.loadState(answer.value);
		break;
	case EsPanelEffect::DeleteState:
		mActions.deleteState(answer.value);
		break;
	case EsPanelEffect::CreateState:
		mActions.createState();
		break;
	case EsPanelEffect::WaitForSave:
		mActions.waitForSave(answer.value != 0);
		break;
	case EsPanelEffect::Nothing:
		break;
	}
	if (answer.closes)
		close();
	else
		refresh();
}
