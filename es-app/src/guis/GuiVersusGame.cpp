#include "guis/GuiVersusGame.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiVersus.h"
#include "versus/VersusQuickMatch.h"
#include "versus/VersusWait.h"

GuiVersusGame::GuiVersusGame(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
    : GuiSettings(window, versus->name)
{
	setSubTitle(_("The public list of RetroArch shows the IP address of the host."));
	addWithDescription(_("QUICK MATCH"), _("Finds an opponent with a good connection to you."), nullptr, [window, versus, game]
	    { VersusQuickMatch::start(window, versus, game); });
	if (VersusWait::isRunning(*versus))
		addWithDescription(_("STOP WAITING"), _("ES looks for an opponent in the background."), nullptr, [this]
		    {
			    VersusWait::cancel();
			    close(); });
	else
		addWithDescription(_("WAIT IN THE BACKGROUND"), _("ES tells you when there is an opponent."), nullptr, [this, window, versus, game]
		    {
			    VersusWait::start(window, versus, game);
			    window->displayNotificationMessage(_("ES looks for an opponent in the background."));
			    close(); });
	addWithDescription(_("PLAY WITH A FRIEND"), _("Creates a match and gives you a code to share."), nullptr, [window, versus, game]
	    { GuiVersusHost::show(window, versus, game); });
}
