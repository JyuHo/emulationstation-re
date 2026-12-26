#include "guis/GuiMenuInternal.h"
#include "guis/UpdateOffer.h"

// Application updates, downloads and the network availability check.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openUpdatesSettings()
{
	GuiSettings* updateGui = new GuiSettings(mWindow, _("UPDATES & DOWNLOADS").c_str());

	updateGui->addGroup(_("EMULATIONSTATION"));
	auto channel = updateGui->addOptionList(_("UPDATE CHANNEL"), _("Stable only offers the releases. Beta also offers the pre-releases, to try the new features first."),
	    { { _("STABLE"), "stable" }, { _("BETA"), "beta" } }, "UpdateChannel", true, [window = mWindow]
	    {
		if (UpdateOffer::isBackPossible())
			window->postToUiThread([window] { checkSelfUpdate(window); }); });
	updateGui->addEntry(_("CHECK FOR UPDATES"), true, [this, channel]
	    {
		// the page only saves its settings when it closes
		if (Settings::getInstance()->setString("UpdateChannel", channel->getSelected()))
			Settings::getInstance()->saveFile();
		if (checkNetwork())
			checkSelfUpdate(mWindow); });
	updateGui->addSwitch(_("CHECK FOR UPDATES AT STARTUP"), _("Shows a notification in the top right corner when a new version is available."), "CheckUpdatesAtStartup", true, nullptr);

	updateGui->addGroup(_("DOWNLOADS"));

	// Themes installer/browser
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::THEMESDOWNLOADER))
	{
		updateGui->addEntry(_("THEMES"), true, [this]
		    {
			if (!checkNetwork())
				return;

			mWindow->pushGui(new GuiThemeInstaller(mWindow)); });
	}

	// The Bezel Project: the bezels of the player's games, downloaded from its GitHub repositories
	updateGui->addEntry(_("THE BEZEL PROJECT"), true, [this]
	    {
		if (!checkNetwork())
			return;

		mWindow->pushGui(new GuiBezelInstaller(mWindow)); });

	mWindow->pushGui(updateGui);
}

// Update EmulationStation itself: compare with the latest release, then install its package
void GuiMenuPages::checkSelfUpdate(Window* window)
{
	struct UpdateCheck
	{
		std::optional<selfupdate::Release> release;
		std::string error;
		std::string platform;
	};

	const auto check = [](auto)
	{
		UpdateCheck result;
		result.platform = SelfUpdater::platform();
		result.release = SelfUpdater::fetchLatest(&result.error);
		return result;
	};
	const auto show = [window](const UpdateCheck& result)
	{
		if (result.release)
			UpdateOffer::show(window, *result.release, result.platform, [window]
			    { installSelfUpdate(window); });
		else
			window->pushGui(new GuiMsgBox(window, _("CANNOT CHECK FOR UPDATES") + "\n" + result.error, _("OK"), nullptr, ICON_ERROR));
	};
	window->pushGui(new GuiLoading<UpdateCheck>(window, _("CHECKING FOR UPDATES"), check, show));
}

void GuiMenuPages::installSelfUpdate(Window* window)
{
	window->pushGui(new GuiLoading<std::pair<std::string, int>>(window, _("UPDATING EMULATIONSTATION"), [](IGuiLoadingHandler* gui)
	    { return SelfUpdater::install([gui](const std::string& line)
		      { gui->setText(line); }); }, [window](const std::pair<std::string, int>& result)
	    {
			if (result.second != 0)
			{
				window->pushGui(new GuiMsgBox(window, _("THE UPDATE FAILED") + "\n" + result.first, _("OK"), nullptr, ICON_ERROR));
				return;
			}

			window->pushGui(new GuiMsgBox(window, _("EMULATIONSTATION WAS UPDATED. RESTART IT NOW?"),
				_("YES"), [] { Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART); },
				_("NO"), nullptr)); }));
}

bool GuiMenuPages::checkNetwork()
{
	if (ApiSystem::getInstance()->getIpAddress() == "NOT CONNECTED")
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
		return false;
	}

	return true;
}
