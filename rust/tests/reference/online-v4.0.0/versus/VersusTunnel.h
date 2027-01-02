#pragma once
#ifndef ES_APP_VERSUS_VERSUS_TUNNEL_H
#define ES_APP_VERSUS_VERSUS_TUNNEL_H

#include "versus/Versus.h"
#include "versus/VersusMailbox.h"
#include "versus/VersusTunnelGame.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

class VersusSocket;

// A match goes through the server, so that nobody sees the address of the other player: the game speaks to ES, which gives
// what it says to the server. Works in its own thread, until it is destroyed.
class VersusTunnel
{
  public:
	static std::shared_ptr<VersusTunnel> open(const VersusCode& code, bool isHost);

	~VersusTunnel();
	VersusTunnel(const VersusTunnel&) = delete;
	VersusTunnel& operator=(const VersusTunnel&) = delete;

	// Once both players agree on the game. Gives the port for it on this computer, or 0 when there is none
	uint16_t openGame(bool isFlycast)
	{
		return mGame.open(isFlycast, mIsHost);
	}

	VersusMailbox& mail()
	{
		return mMail;
	}

  private:
	VersusTunnel(std::string path, bool isHost);

	void run();
	bool exchange(VersusSocket& server);
	bool receive(VersusSocket& server);

	void meet(bool isThere);

	const std::string mPath;
	const bool mIsHost;
	VersusTunnelGame mGame;
	std::atomic<bool> mStops = false;
	VersusMailbox mMail;
	std::thread mThread;   // the last one: it uses the others
};

#endif   // ES_APP_VERSUS_VERSUS_TUNNEL_H
