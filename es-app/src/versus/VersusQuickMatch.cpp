#include "versus/VersusQuickMatch.h"

#include "LocaleES.h"
#include "guis/GuiVersus.h"
#include "guis/GuiVersusSearch.h"
#include "utils/StringUtil.h"
#include "versus/VersusGames.h"
#include "versus/VersusWait.h"

void VersusQuickMatch::start(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
{
	VersusWait::cancel();
	const auto search = std::make_shared<VersusSearch>(versus, game);
	GuiVersusSearch::open(window, versus, game, [search](const VersusProgress& progress, VersusSearchResult& result)
	    { result.match = search->run(progress, result.error); });
}

void VersusQuickMatch::meet(Window* window, const std::shared_ptr<VersusSearch>& search)
{
	// not the one of the start of the search: the lists may have been read again since
	FileData* game = VersusGames::findGame(*search->versus());
	if (game == nullptr)
		return GuiVersus::showError(window, _("THE MATCH CANNOT START."));

	GuiVersusSearch::open(window, search->versus(), game, [search, game](const VersusProgress& progress, VersusSearchResult& result)
	    {
		    progress.tell(Utils::String::format(_("WAITING FOR %s").c_str(), search->opponent().label().c_str()));
		    if (search->accept(progress, result.error))
			    result.match = search->meet(game, progress, result.error);
		    else
			    result.isRefused = !progress.isCancelled(); });
}
