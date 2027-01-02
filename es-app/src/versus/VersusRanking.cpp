#include "versus/VersusRanking.h"

#include "es_rust_online_challenges.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"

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
    : mBest(es_versus_open_best(OnlinePlayHost::get(), versus.get()), es_versus_close_best)
{
}

void VersusRanking::update()
{
	if (mState != State::Asking)
		return;

	switch (es_versus_update_best(mBest.get(), &mOwn, &mPlayers, addPlayer))
	{
	case EsVersusBestState::Asking:
		break;
	case EsVersusBestState::Ready:
		mState = State::Ready;
		break;
	case EsVersusBestState::Failed:
		mState = State::Failed;
		break;
	}
}
