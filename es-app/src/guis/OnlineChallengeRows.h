#pragma once
#ifndef ES_APP_GUIS_ONLINE_CHALLENGE_ROWS_H
#define ES_APP_GUIS_ONLINE_CHALLENGE_ROWS_H

// Passes the scores and runs of a challenge to es_rust_online_versus.h, and puts its rows back on the page.

#include "challenges/Challenges.h"
#include "es_rust_online_versus.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <string>
#include <vector>

namespace OnlineChallengeRows
{
	// The shown scores stay in `shown` while the views point to their texts.
	// The rank and the highlight of each line are decided by Rust.
	inline void scores(const Challenge& challenge, const std::vector<ChallengeScore>& scores, std::vector<std::string>& shown, std::vector<EsOnlineChallengeScore>& views)
	{
		shown.clear();
		shown.reserve(scores.size());
		for (const ChallengeScore& score : scores)
			shown.push_back(challenge.show(score.score));
		views.clear();
		views.reserve(scores.size());
		for (size_t i = 0; i < scores.size(); ++i)
			views.push_back({ Utils::RustText::view(scores[i].player), scores[i].score, Utils::RustText::view(shown[i]) });
	}

	// The times and scores of the runs that count; the other ones keep empty texts
	inline void runs(const Challenge& challenge, const std::vector<ChallengeRun>& runs, std::vector<std::string>& times, std::vector<std::string>& scores, std::vector<EsOnlineChallengeRun>& views)
	{
		times.assign(runs.size(), {});
		scores.assign(runs.size(), {});
		views.clear();
		views.reserve(runs.size());
		for (size_t i = 0; i < runs.size(); ++i)
		{
			if (runs[i].counts())
			{
				times[i] = Utils::Time::timeToString(runs[i].time, Utils::Time::getSystemDateFormat(true));
				scores[i] = challenge.show(runs[i].score);
			}
			views.push_back({ Utils::RustText::view(times[i]), Utils::RustText::view(scores[i]), runs[i].counts() });
		}
	}

	// EsAddChallengeRow for the rows of the page, whose fields are the ones of EsOnlineChallengeRow.
	template <typename Row>
	void addRow(void* out, const EsOnlineChallengeRow* row)
	{
		static_cast<std::vector<Row>*>(out)->push_back({ Utils::RustText::text(row->rank), Utils::RustText::text(row->name), Utils::RustText::text(row->score), row->isPlayer });
	}
}   // namespace OnlineChallengeRows

#endif   // ES_APP_GUIS_ONLINE_CHALLENGE_ROWS_H
