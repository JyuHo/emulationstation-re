#include "guis/GuiMenuInternal.h"
#include "guis/UpdateOffer.h"

#include "es_rust_ui_final_guards.h"
#include "es_rust_ui_layout.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// Application updates, downloads and the network availability check.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openUpdatesSettings()
{
	GuiSettings* updateGui = new GuiSettings(mWindow, _("UPDATES & DOWNLOADS").c_str());

	updateGui->addPart(EsSettingsPart::Updates, { .open = [this, updateGui](EsRowAction action)
	                                                {
		if (action == EsRowAction::UpdateChannel)
			addUpdateChannel(updateGui);
		else if (!checkNetwork())
			return;
		else if (action == EsRowAction::Themes)
			mWindow->pushGui(new GuiThemeInstaller(mWindow));
		else
			mWindow->pushGui(new GuiBezelInstaller(mWindow)); } });

	mWindow->pushGui(updateGui);
}

// The channel, and the entry that looks for a version in it
void GuiMenuPages::addUpdateChannel(GuiSettings* updateGui)
{
	std::vector<std::pair<std::string, std::string>> channels;
	es_update_channel_choices(Utils::RustText::view(Settings::getInstance()->getString("UpdateChannel")), &channels, [](void* out, EsRowLabel label, EsText value, bool)
	    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(settingsRowText(label), Utils::RustText::text(value)); });
	auto channel = updateGui->addOptionList(_("UPDATE CHANNEL"), _("Stable only offers the releases. Beta also offers the pre-releases, to try the new features first."),
	    channels, "UpdateChannel", true, [window = mWindow]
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
#if defined(_WIN32)
		    // The update helper runs the installer once ES has closed and starts the new one itself
		    return;
#else
		    window->pushGui(new GuiMsgBox(window, _("EMULATIONSTATION WAS UPDATED. RESTART IT NOW?"), _("YES"), []
		        { Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART); }, _("NO"), nullptr));
#endif
	    }));
}

bool GuiMenuPages::checkNetwork()
{
	if (!es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
		return false;
	}

	return true;
}
