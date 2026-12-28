#include "ContentInstaller.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"

// One question for all the emulators that are being installed
void ContentInstaller::offerVisualCpp(Window* window)
{
	static bool isAsking = false;
	const std::string name = "Microsoft Visual C++";
	if (isAsking || IsInQueue(CONTENT_VISUAL_CPP_INSTALL, name))
		return;

	isAsking = true;
	const std::string text = _("This emulator needs Microsoft Visual C++, which this computer does not have. Install it now?\nWindows will ask for your permission, once for all the emulators.");
	const auto install = [window, name]
	{
		isAsking = false;
		Enqueue(window, CONTENT_VISUAL_CPP_INSTALL, name);
	};
	window->pushGui(new GuiMsgBox(window, text, _("INSTALL"), install, _("LATER"), []
	    { isAsking = false; }));
}
