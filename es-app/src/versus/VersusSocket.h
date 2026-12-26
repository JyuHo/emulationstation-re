#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SOCKET_H
#define ES_APP_VERSUS_VERSUS_SOCKET_H

#include <atomic>
#include <memory>
#include <string>

struct curl_slist;

// A WebSocket to the matchmaking server, for one thread. "error" is a text for the player.
class VersusSocket
{
  public:
	struct Message
	{
		enum class Kind
		{
			Nothing,   // not yet
			Text,
			Packets,
			Closed
		};

		Kind kind = Kind::Nothing;
		std::string content;
	};

	VersusSocket();

	// Waits for the server. "token" is empty for a player without a profile
	bool open(const std::string& path, const std::string& token, const std::atomic<bool>& isCancelled, std::string& error);

	bool send(const std::string& message);
	bool keepAlive();   // the server forgets a connection where nothing happens
	Message receive();

	// Until there is something to read here or in "other"
	void wait(int other, int milliseconds) const;

	// Why the server closed the connection
	static std::string explain(const std::string& reason);

  private:
	bool sendAs(const std::string& message, unsigned int kind);

	std::unique_ptr<void, void (*)(void*)> mCurl;
	std::unique_ptr<curl_slist, void (*)(curl_slist*)> mHeaders;
	int mSocket = -1;
	std::string mPart;   // of a message that is not complete
};

#endif   // ES_APP_VERSUS_VERSUS_SOCKET_H
