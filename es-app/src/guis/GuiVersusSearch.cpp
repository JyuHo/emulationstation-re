#include "guis/GuiVersusSearch.h"

#include "FileData.h"
#include "InputConfig.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust_ui_more.h"
#include "guis/GuiVersus.h"
#include "versus/VersusWait.h"

GuiVersusSearch::GuiVersusSearch(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const Work& work, const Cancelled& isCancelled)
    : GuiLoading<Result>(
          window, _("PLEASE WAIT"), [work, isCancelled](IGuiLoadingHandler* page)
          {
	          Result result;
	          work({ [isCancelled]
	              { return isCancelled->load(); }, [page](const std::string& text)
	              { page->setText(text); } }, result);
	          return result; },
          [window, versus, game](const Result& result)
          {
	          switch (es_versus_search_outcome(result.match != nullptr, !result.error.empty(), result.isRefused))
	          {
	          case EsVersusSearchOutcome::Play:
		          GuiVersus::play(window, game, result.match);
		          break;
	          case EsVersusSearchOutcome::Error:
		          GuiVersus::showError(window, result.error);
		          break;
	          case EsVersusSearchOutcome::Refused:
		          window->displayNotificationMessage(_("The other player did not accept. ES looks for another one."));
		          VersusWait::start(window, versus, game);
		          break;
	          case EsVersusSearchOutcome::None:
		          break;
	          } }),
      mIsCancelled(isCancelled)
{
}

void GuiVersusSearch::open(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const Work& work)
{
	window->pushGui(new GuiVersusSearch(window, versus, game, work, std::make_shared<std::atomic<bool>>(false)));
}

bool GuiVersusSearch::input(InputConfig* config, Input input)
{
	if (es_versus_search_cancels(config->isMappedTo(BUTTON_BACK, input), input.value != 0))
	{
		setText(_("PLEASE WAIT"));
		mIsCancelled->store(true);   // the page closes when the search has stopped
	}
	return true;
}

std::vector<HelpPrompt> GuiVersusSearch::getHelpPrompts()
{
	return { HelpPrompt(BUTTON_BACK, _("CANCEL")) };
}
