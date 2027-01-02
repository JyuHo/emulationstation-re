#include "versus/VersusPlayers.h"

#include "HttpReq.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusServer.h"

#include <algorithm>

VersusPlayers::VersusPlayers() = default;
VersusPlayers::~VersusPlayers() = default;

bool VersusPlayers::update(int deltaTime)
{
	constexpr int pause = 15000;

	mWait -= deltaTime;
	if (mRequest == nullptr)
	{
		if (mWait <= 0)
			mRequest = VersusServer::askPlayers();
		return false;
	}
	if (mRequest->status() == HttpReq::REQ_IN_PROGRESS)
		return false;

	mAnswer = mRequest->status() == HttpReq::REQ_SUCCESS ? mRequest->getContent() : "";
	mRequest.reset();
	mWait = pause;
	return true;
}

int VersusPlayers::waiting(const Versus& versus) const
{
	return std::max(0, es_versus_waiting(Utils::RustText::view(mAnswer), versus.get()));
}
