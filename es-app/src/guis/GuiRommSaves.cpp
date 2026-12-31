#include "guis/GuiRommSaves.h"

#include "romm/RommSaves.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "Window.h"
#include "es_rust_romm_pages.h"
#include "es_rust_ui_finish.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/RommPageText.h"
#include "utils/RustText.h"

#include <memory>

using Utils::RustText::view;

namespace
{
	std::string saveErrorText(const std::string& message)
	{
		std::string text;
		es_romm_save_error(view(message), &text, appendRommText);
		return text;
	}

	struct CheckResult
	{
		Romm::SaveCheck check = Romm::SaveCheck::Ready;
		Romm::SaveConflict conflict;
		std::string message;
	};

	void resume(FileData* game, const std::function<void()>& onReady)
	{
		Romm::RommSaves::markChecked(game->getPath());
		onReady();
	}

	void resolve(Window* window, FileData* game, bool useServer, const std::function<void()>& onReady)
	{
		window->pushGui(new GuiLoading<bool>(window, _("UPDATING SAVES..."), [game, useServer](IGuiLoadingHandler*)
		    {
				std::string message;
				bool ok = Romm::RommSaves::resolve(game, useServer, message);
				if (!ok)
					LOG(LogWarning) << "RomM: save conflict resolution failed: " << message;

				return ok; }, [window, game, onReady](bool ok)
		    {
				if (!ok)
				{
				    window->pushGui(new GuiMsgBox(window, saveErrorText(""), _("PLAY WITH THE LOCAL SAVE"), [window, game, onReady]
				        { resume(game, onReady); }, _("CANCEL"), nullptr, ICON_WARNING));
				    return;
			    }

			    resume(game, onReady); }));
	}

	void ask(Window* window, FileData* game, const CheckResult& result, const std::function<void()>& onReady)
	{
		std::string text;
		es_romm_save_conflict(view(game->getName()), result.conflict.count, view(result.conflict.remoteDate), view(result.conflict.localDate), &text, appendRommText);

		window->pushGui(new GuiMsgBox(window, text, _("USE CLOUD SAVE"), [window, game, onReady]
		    { resolve(window, game, true, onReady); }, _("KEEP THIS DEVICE"), [window, game, onReady]
		    { resolve(window, game, false, onReady); }, _("CANCEL"), nullptr, ICON_QUESTION));
	}
}   // namespace

void GuiRommSaves::checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady)
{
	const bool hasGame = game != nullptr;
	if (!es_romm_saves_should_check(hasGame, hasGame && Romm::RommSaves::isEnabled()))
	{
		onReady();
		return;
	}

	window->pushGui(new GuiLoading<CheckResult>(window, _("SYNCHRONIZING SAVES..."), [game](IGuiLoadingHandler*)
	    {
			CheckResult result;
			result.check = Romm::RommSaves::beforeLaunch(game, result.conflict, result.message);
			return result; }, [window, game, onReady](const CheckResult& result)
	    {
			switch (es_romm_save_action(static_cast<uint8_t>(result.check)))
			{
			case EsRommSaveAction::Resume:
				resume(game, onReady);
				break;

			case EsRommSaveAction::AskConflict:
				ask(window, game, result, onReady);
				break;

			case EsRommSaveAction::Error:
			default:
			    window->pushGui(new GuiMsgBox(window, saveErrorText(result.message), _("PLAY WITH THE LOCAL SAVE"), [window, game, onReady]
			        { resume(game, onReady); }, _("CANCEL"), nullptr, ICON_WARNING));
			    break;
		    } }));
}
