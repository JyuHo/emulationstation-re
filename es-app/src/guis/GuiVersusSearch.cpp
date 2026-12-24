#include "guis/GuiVersusSearch.h"

#include "FileData.h"
#include "InputConfig.h"
#include "LocaleES.h"
#include "Window.h"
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
	          if (result.match != nullptr)
		          GuiVersus::play(window, game, result.match);
	          else if (!result.error.empty())
		          GuiVersus::showError(window, result.error);
	          else if (result.isRefused)
	          {
		          window->displayNotificationMessage(_("The other player did not accept. ES looks for another one."));
		          VersusWait::start(window, versus, game);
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
	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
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
