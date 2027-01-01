#include "versus/VersusJoin.h"

#include "es_rust_versus_app.h"
#include "utils/RustText.h"
#include "versus/VersusAppText.h"
#include "versus/VersusFiles.h"
#include "versus/VersusJoinHost.h"

VersusJoin VersusJoin::check(const Versus& versus, FileData* game, const EsVersusPrints& theirs)
{
	VersusJoin found;
	found.game = game;
	const VersusFiles files = VersusFiles::check(versus, game);
	VersusJoinHostContext context{ versus, game, &files };
	const EsVersusJoinHost host = versusJoinHost(context);

	std::string message;
	const EsVersusJoinResult result = es_versus_join_check(versus.isFlycast, Utils::RustText::view(versus.name), Utils::RustText::view(versus.core),
	    files.isRight(), files.isDifferent(), &host, theirs, &message, appendVersusAppText);
	if (result == EsVersusJoinResult::Error)
		found.error = std::move(message);
	else if (result == EsVersusJoinResult::Question)
		found.question = std::move(message);
	return found;
}
