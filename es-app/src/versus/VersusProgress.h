#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PROGRESS_H
#define ES_APP_VERSUS_VERSUS_PROGRESS_H

#include <functional>
#include <string>

struct EsVersusProgress;

// What the page of a search and its work say to each other
struct VersusProgress
{
	std::function<bool()> isCancelled;              // the player gave up
	std::function<void(const std::string&)> tell;   // shows what happens

	EsVersusProgress forRust() const;   // for the time of the work
};

#endif   // ES_APP_VERSUS_VERSUS_PROGRESS_H
