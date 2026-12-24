#pragma once
#ifndef ES_APP_VERSUS_VERSUS_QUICK_MATCH_H
#define ES_APP_VERSUS_VERSUS_QUICK_MATCH_H

#include "versus/Versus.h"

#include <memory>

class FileData;
class VersusSearch;
class Window;

// The pages that lead to a match against anybody
namespace VersusQuickMatch
{
	void start(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game);

	// The player accepted an opponent who was found in the background: waits for them to accept too
	void meet(Window* window, const std::shared_ptr<VersusSearch>& search);
}   // namespace VersusQuickMatch

#endif   // ES_APP_VERSUS_VERSUS_QUICK_MATCH_H
