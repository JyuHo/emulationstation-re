#include "versus/VersusJoin.h"

#include "LocaleES.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"
#include "versus/VersusProgram.h"

VersusJoin VersusJoin::check(const Versus& versus, FileData* game, const EsVersusPrints& theirs)
{
	VersusJoin found;
	found.game = game;
	const VersusFiles files = VersusFiles::check(versus, game);
	EsVersusPrints prints{};
	if (!files.isRight() && (versus.isFlycast || !files.isDifferent()))
		found.error = versus.name + "\n" + files.advice();
	else if (!VersusGames::readPrints(versus, game, prints))
		found.error = VersusProgram::notInstalled(versus);
	else if (prints.core != theirs.core)
		found.error = versus.isFlycast ? _("You do not have the same version of Flycast as the other player. Update it on both computers.")
		                               : _("You do not have the same version of the core as your friend. Update it on both computers:") + " " + versus.core;
	// the files of an arcade game can be put together in several ways: it may work
	else if (prints.game != theirs.game && !versus.isFlycast)
		found.question = (files.isRight() ? _("Your friend's file of this game is not the same as yours, which is right.") : files.advice()) + "\n" +
		    _("The match may stop working. Join anyway?");
	return found;
}
