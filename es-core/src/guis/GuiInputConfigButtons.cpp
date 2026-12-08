#include "guis/GuiInputConfig.h"

#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "resources/Font.h"
#include "components/ComponentGrid.h"
#include "guis/GuiMsgBox.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "Window.h"

// Creates the OK/CANCEL row. OK checks that a hotkey was assigned because it is
// needed to leave games with a controller; if it is missing the user is offered
// select-as-hotkey, a disabled hotkey, or a chance to go back.
void GuiInputConfig::setupButtons(const std::function<void()>& okCallback)
{
	// buttons
	std::vector<std::shared_ptr<ButtonComponent>> buttons;
	std::function<void()> okFunction = [this, okCallback]
	{
		InputManager::getInstance()->writeDeviceConfig(mTargetConfig);   // save
		if (okCallback)
			okCallback();
		delete this;
	};
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("OK"), "ok", [this, okFunction]
	    { 
		// check if the hotkey enable button is set. if not prompt the user to use select or nothing.
		Input input;
		if (!mTargetConfig->getInputByName("hotkey", &input)) { 
			mWindow->pushGui(new GuiMsgBox(mWindow,
				_("NO HOTKEY BUTTON HAS BEEN ASSIGNED. THIS IS REQUIRED FOR EXITING GAMES WITH A CONTROLLER. DO YOU WANT TO USE THE SELECT BUTTON AS YOUR HOTKEY?"),  
				_("SET SELECT AS HOTKEY"), [this, okFunction] { 
					Input input;
					mTargetConfig->getInputByName("Select", &input);
					mTargetConfig->mapInput("hotkey", input); 
					okFunction();
					},
				_("DO NOT ASSIGN HOTKEY"), [this, okFunction] { 
					// for a disabled hotkey enable button, set to a key with id 0,
					// so the input configuration script can be backwards compatible.
					mTargetConfig->mapInput("hotkey", Input(DEVICE_KEYBOARD, TYPE_KEY, 0, 1, true)); 
					okFunction();
				}
			));
		} else {
			okFunction();
		} }));

	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CANCEL"), "cancel", [this]
	    { delete this; }));

	mButtonGrid = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 6), true, false);
}
