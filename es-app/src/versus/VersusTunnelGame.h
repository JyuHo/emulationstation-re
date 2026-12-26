#pragma once
#ifndef ES_APP_VERSUS_VERSUS_TUNNEL_GAME_H
#define ES_APP_VERSUS_VERSUS_TUNNEL_GAME_H

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

struct EsVersusTunnel;

// The side of a tunnel where the game is, on this computer. Any thread can use it. Until it is open, nothing comes from it and
// what it receives is lost.
class VersusTunnelGame
{
  public:
	VersusTunnelGame();

	// Gives the port for the game, or 0 when there is none
	uint16_t open(bool isFlycast, bool isHost);

	// What the game says, when it is time to send it. Gives how long to wait for the next one, in milliseconds.
	int gather(std::string& message);

	// Can be read once the game has something to say. -1 when there is nothing to wait for
	int socket();

	void receive(const std::string& message);   // from the other player
	void hangUp();                              // the other player has left

  private:
	std::mutex mMutex;
	std::unique_ptr<EsVersusTunnel, void (*)(EsVersusTunnel*)> mTunnel;
};

#endif   // ES_APP_VERSUS_VERSUS_TUNNEL_GAME_H
