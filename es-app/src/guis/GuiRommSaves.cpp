#include "guis/GuiRommSaves.h"

#include "romm/RommSaves.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"

#include <memory>

namespace
{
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
					window->pushGui(new GuiMsgBox(window, _("THE SAVES COULD NOT BE SYNCHRONIZED."),
						_("PLAY WITH THE LOCAL SAVE"), [window, game, onReady] { resume(game, onReady); },
						_("CANCEL"), nullptr, ICON_WARNING));
					return;
				}

				resume(game, onReady); }));
	}

	void ask(Window* window, FileData* game, const CheckResult& result, const std::function<void()>& onReady)
	{
		std::string text = _("SAVE CONFLICT") + "\n" + game->getName();
		if (result.conflict.count > 1)
			text += "\n" + std::to_string(result.conflict.count) + " " + _("SAVE SLOTS");
		else
			text += "\n" + _("THIS GAME WAS SAVED ON ANOTHER DEVICE.");

		if (!result.conflict.remoteDate.empty())
			text += "\n" + _("CLOUD") + ": " + result.conflict.remoteDate;
		if (!result.conflict.localDate.empty())
			text += "\n" + _("THIS DEVICE") + ": " + result.conflict.localDate;

		window->pushGui(new GuiMsgBox(window, text, _("USE CLOUD SAVE"), [window, game, onReady]
		    { resolve(window, game, true, onReady); }, _("KEEP THIS DEVICE"), [window, game, onReady]
		    { resolve(window, game, false, onReady); }, _("CANCEL"), nullptr, ICON_QUESTION));
	}
}   // namespace

void GuiRommSaves::checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady)
{
	if (game == nullptr || !Romm::RommSaves::isEnabled())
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
			switch (result.check)
			{
			case Romm::SaveCheck::Ready:
				resume(game, onReady);
				break;

			case Romm::SaveCheck::Conflict:
				ask(window, game, result, onReady);
				break;

			case Romm::SaveCheck::Failed:
			default:
				window->pushGui(new GuiMsgBox(window,
					result.message.empty() ? _("THE SAVES COULD NOT BE SYNCHRONIZED.") : result.message,
					_("PLAY WITH THE LOCAL SAVE"), [window, game, onReady] { resume(game, onReady); },
					_("CANCEL"), nullptr, ICON_WARNING));
				break;
			} }));
}
