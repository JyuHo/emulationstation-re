#include "versus/VersusTunnelGame.h"

#include "es_rust.h"
#include "utils/RustText.h"

VersusTunnelGame::VersusTunnelGame()
    : mTunnel(nullptr, es_versus_close_tunnel)
{
}

uint16_t VersusTunnelGame::open(bool isFlycast, bool isHost)
{
	uint16_t port = 0;
	const std::scoped_lock lock(mMutex);
	mTunnel.reset(es_versus_open_tunnel(isFlycast, isHost, &port));
	return mTunnel != nullptr ? port : 0;
}

int VersusTunnelGame::gather(std::string& message)
{
	constexpr int patience = 100;
	const std::scoped_lock lock(mMutex);
	return mTunnel != nullptr ? es_versus_gather(mTunnel.get(), &message, Utils::RustText::append) : patience;
}

int VersusTunnelGame::socket()
{
	const std::scoped_lock lock(mMutex);
	return mTunnel != nullptr ? es_versus_tunnel_socket(mTunnel.get()) : -1;
}

void VersusTunnelGame::receive(const std::string& message)
{
	const std::scoped_lock lock(mMutex);
	if (mTunnel != nullptr)
		es_versus_receive(mTunnel.get(), Utils::RustText::view(message));
}

void VersusTunnelGame::hangUp()
{
	const std::scoped_lock lock(mMutex);
	if (mTunnel != nullptr)
		es_versus_hang_up(mTunnel.get());
}
