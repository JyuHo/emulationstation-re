#include "versus/VersusRanking.h"

#include "HttpReq.h"
#include "es_rust.h"
#include "online/OnlineKey.h"
#include "online/OnlineProfile.h"
#include "utils/RustText.h"
#include "versus/VersusHttp.h"

using namespace Utils;

namespace
{
	void addPlayer(void* out, const EsVersusRanked* player) noexcept
	{
		static_cast<std::vector<VersusRanking::Player>*>(out)->push_back(
		    { RustText::text(player->name), RustText::text(player->avatar), player->color, player->record });
	}
}   // namespace

VersusRanking::VersusRanking(const Versus& versus)
{
	const std::string key = OnlineProfile::load() ? OnlineKey::own() : "";
	std::string question;
	es_versus_ask_ranking(versus.get(), RustText::view(key), &question, RustText::append);
	mRequest = VersusHttp::post("/v1/ranking", question);
}

VersusRanking::~VersusRanking() = default;

void VersusRanking::update()
{
	if (mRequest == nullptr || mRequest->status() == HttpReq::REQ_IN_PROGRESS)
		return;
	const std::string answer = mRequest->status() == HttpReq::REQ_SUCCESS ? mRequest->getContent() : "";
	mRequest.reset();
	mState = es_versus_ranking(RustText::view(answer), &mOwn, &mPlayers, addPlayer) ? State::Ready : State::Failed;
}
