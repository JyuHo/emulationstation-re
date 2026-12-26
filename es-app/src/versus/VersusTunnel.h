#pragma once
#ifndef ES_APP_VERSUS_VERSUS_TUNNEL_H
#define ES_APP_VERSUS_VERSUS_TUNNEL_H

#include "versus/Versus.h"
#include "versus/VersusMailbox.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

struct EsVersusTunnel;
class VersusSocket;

// A match of Flycast goes through the server, so that nobody sees the address of the other player: Flycast sends its packets to
// ES, which gives them to the server. Works in its own thread, until it is destroyed.
class VersusTunnel
{
  public:
	// Null when this computer has no port for it
	static std::shared_ptr<VersusTunnel> open(const VersusCode& code, bool isHost);

	~VersusTunnel();
	VersusTunnel(const VersusTunnel&) = delete;
	VersusTunnel& operator=(const VersusTunnel&) = delete;

	// Where Flycast sends its packets, on this computer
	uint16_t port() const
	{
		return mPort;
	}

	VersusMailbox& mail()
	{
		return mMail;
	}

  private:
	struct Way
	{
		std::unique_ptr<EsVersusTunnel, void (*)(EsVersusTunnel*)> tunnel;
		uint16_t port;
		int socket;
	};

	VersusTunnel(Way way, std::string path);

	void run();
	bool exchange(VersusSocket& server);
	bool receive(VersusSocket& server);

	const std::unique_ptr<EsVersusTunnel, void (*)(EsVersusTunnel*)> mTunnel;   // only for the thread
	const uint16_t mPort;
	const int mSocket;
	const std::string mPath;
	std::atomic<bool> mStops = false;
	VersusMailbox mMail;
	std::thread mThread;   // the last one: it uses the others
};

#endif   // ES_APP_VERSUS_VERSUS_TUNNEL_H
