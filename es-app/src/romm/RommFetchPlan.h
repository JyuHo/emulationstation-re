#pragma once
#ifndef ES_APP_ROMM_FETCH_PLAN_H
#define ES_APP_ROMM_FETCH_PLAN_H

#include <cstdint>
#include <string>
#include <vector>

struct EsText;

namespace Romm
{
	// A media to download with its rom. The texts are copies: those that Rust gives only live during the call.
	struct FetchMedia
	{
		int32_t media = 0;
		std::string directory;
		std::string file;
		std::string path;   // on the server
		bool removeFirst = false;
	};

	// One directory, file, address and flag for each media, in the order of Media. fresh: replace cached copies.
	std::vector<FetchMedia> fetchPlan(const std::vector<std::string>& directories, const std::vector<std::string>& files,
	    const std::vector<std::string>& urls, const std::vector<uint8_t>& wanted, bool fresh, bool (*exists)(EsText path));
}   // namespace Romm

#endif   // ES_APP_ROMM_FETCH_PLAN_H
