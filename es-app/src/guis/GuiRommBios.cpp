#include "guis/GuiRommBios.h"

#include "romm/RommBios.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"

#include <string>

namespace
{
	std::string resultText(const Romm::BiosDownloadResult& result)
	{
		std::string text = _("BIOS FILES DOWNLOADED FROM ROMM") + ": " + std::to_string(result.downloaded);
		if (result.notAvailable > 0)
			text += "\n" + _("MISSING BIOS FILES NOT ON ROMM") + ": " + std::to_string(result.notAvailable);
		if (result.failed > 0)
			text += "\n" + _("FAILED DOWNLOADS") + ": " + std::to_string(result.failed);

		return text;
	}
}   // namespace

void GuiRommBios::checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady)
{
	if (game == nullptr || !Romm::shouldCheckBiosAtLaunch(game))
	{
		onReady();
		return;
	}

	window->pushGui(new GuiLoading<Romm::BiosDownloadResult>(window, _("CHECKING BIOS FILES..."), [game](IGuiLoadingHandler* gui)
	    {
			std::string system = game->getSourceFileData()->getSystem()->getName();
			auto missing = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION)
				? Romm::findMissingBios(system)
				: Romm::missingFirmwareForSystem(system);
			return Romm::downloadMissingBios(missing, [gui](const std::string& file)
				{ gui->setText(_("BIOS FROM ROMM") + "\r\n" + file); }); }, [window, game, onReady](Romm::BiosDownloadResult result)
	    {
			Romm::markBiosChecked(game);

			if (result.downloaded > 0)
				window->displayNotificationMessage(_("BIOS FILES DOWNLOADED FROM ROMM") + " (" + std::to_string(result.downloaded) + ")");

			onReady(); }));
}

void GuiRommBios::downloadAll(Window* window)
{
	size_t count = Romm::firmwareCount();
	if (count == 0)
	{
		window->pushGui(new GuiMsgBox(window, _("NO ROMM FIRMWARE AVAILABLE. SYNCHRONIZE FIRST.")));
		return;
	}

	window->pushGui(new GuiMsgBox(window, std::to_string(count) + " " + _("FIRMWARE FILES") + "\n" + _("DOWNLOAD THEM TO THE BIOS FOLDER?"), _("YES"), [window]
	    { window->pushGui(new GuiLoading<Romm::BiosDownloadResult>(window, _("DOWNLOADING FIRMWARE..."), [](IGuiLoadingHandler* gui)
		      { return Romm::downloadAllFirmware([gui](const std::string& file)
			        { gui->setText(_("FIRMWARE FROM ROMM") + "\r\n" + file); }); }, [window](Romm::BiosDownloadResult result)
		      { window->pushGui(new GuiMsgBox(window, resultText(result))); })); }, _("NO"), nullptr));
}

void GuiRommBios::downloadMissing(Window* window)
{
	window->pushGui(new GuiLoading<Romm::BiosDownloadResult>(window, _("CHECKING BIOS FILES..."), [](IGuiLoadingHandler* gui)
	    { auto missing = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION)
		      ? Romm::findMissingBios()
		      : Romm::missingFirmwareForSystem();
	      return Romm::downloadMissingBios(missing, [gui](const std::string& file)
		      { gui->setText(_("BIOS FROM ROMM") + "\r\n" + file); }); }, [window](Romm::BiosDownloadResult result)
	    { window->pushGui(new GuiMsgBox(window, resultText(result))); }));
}
