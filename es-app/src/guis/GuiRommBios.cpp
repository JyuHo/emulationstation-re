#include "guis/GuiRommBios.h"

#include "romm/RommBios.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "es_rust_romm_pages.h"
#include "es_rust_ui_finish.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/RommPageText.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::view;

namespace
{
	std::string resultText(const Romm::BiosDownloadResult& result)
	{
		std::string text;
		es_romm_bios_result(result.downloaded, result.notAvailable, result.failed, &text, appendRommText);
		return text;
	}

	std::string progressText(const std::string& file, bool isFirmware)
	{
		std::string text;
		es_romm_bios_progress(view(file), isFirmware, &text, appendRommText);
		return text;
	}
}   // namespace

void GuiRommBios::checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady)
{
	const bool hasGame = game != nullptr;
	if (!es_romm_bios_should_check(hasGame, hasGame && Romm::shouldCheckBiosAtLaunch(game)))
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
				{ gui->setText(progressText(file, false)); }); }, [window, game, onReady](Romm::BiosDownloadResult result)
	    {
			Romm::markBiosChecked(game);

			if (result.downloaded > 0)
			{
				std::string message;
				es_romm_bios_downloaded_notification(result.downloaded, &message, appendRommText);
				window->displayNotificationMessage(message);
			}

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

	std::string question;
	es_romm_bios_all_question(count, &question, appendRommText);
	window->pushGui(new GuiMsgBox(window, question, _("YES"), [window]
	    { window->pushGui(new GuiLoading<Romm::BiosDownloadResult>(window, _("DOWNLOADING FIRMWARE..."), [](IGuiLoadingHandler* gui)
		      { return Romm::downloadAllFirmware([gui](const std::string& file)
			        { gui->setText(progressText(file, true)); }); }, [window](Romm::BiosDownloadResult result)
		      { window->pushGui(new GuiMsgBox(window, resultText(result))); })); }, _("NO"), nullptr));
}

void GuiRommBios::downloadMissing(Window* window)
{
	window->pushGui(new GuiLoading<Romm::BiosDownloadResult>(window, _("CHECKING BIOS FILES..."), [](IGuiLoadingHandler* gui)
	    { auto missing = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION)
		      ? Romm::findMissingBios()
		      : Romm::missingFirmwareForSystem();
	      return Romm::downloadMissingBios(missing, [gui](const std::string& file)
		      { gui->setText(progressText(file, false)); }); }, [window](Romm::BiosDownloadResult result)
	    { window->pushGui(new GuiMsgBox(window, resultText(result))); }));
}
