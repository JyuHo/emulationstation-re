#pragma once
#ifndef RUST_TESTS_ONLINE_RELAY_H
#define RUST_TESTS_ONLINE_RELAY_H

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// A made-up relay for the stories of the online matches, which only knows what ES says and expects. It joins two ES, or
// plays the other player itself.
class OnlineRelay
{
  public:
	enum Kind   // of RFC 6455
	{
		Text = 1,
		Packets = 2,
		Close = 8,
		Ping = 9
	};

	struct Line
	{
		Kind kind;
		std::string content;
		int hellos = 0;      // what ES has to say before
		int parts = 1;       // the message can come in several ones
		bool ends = false;   // the connection is cut, without a word
	};

	struct Plan
	{
		int refusal = 0;             // the status of an answer that is not a WebSocket
		bool isSilent = false;       // it never answers
		bool joinsPlayers = false;   // two ES meet
		std::vector<Line> lines;     // or what the other player does
	};

	bool start(int port);

	// For the next connections
	void prepare(const Plan& plan);

	// What ES said in this step
	std::multiset<std::string> take();

	// The connections that ES has now
	size_t count() const
	{
		return mCount;
	}

  private:
	struct Client
	{
		int handle;
		std::string room;
		std::string side;
		std::mutex writing;
	};

	struct Frame
	{
		int kind = Close;
		bool isLast = true;
		std::string content;
	};

	void serve(int handle);
	void meet(const std::shared_ptr<Client>& client);
	void play(Client& client, const Plan& plan);
	void relay(const std::shared_ptr<Client>& client);
	void note(const std::string& text);
	void noteMessage(const Client& client, const Frame& message);
	std::shared_ptr<Client> other(const Client& client);
	std::shared_ptr<Client> arrive(const std::shared_ptr<Client>& client);
	std::shared_ptr<Client> find(const Client& client) const;   // with mMutex

	static std::string readHeader(int handle);
	static bool read(int handle, std::string& bytes, size_t size);
	static bool read(int handle, Frame& message);
	static void write(Client& client, int kind, const std::string& content, int parts = 1);
	static bool canRead(int handle, int milliseconds);

	std::mutex mMutex;
	Plan mPlan;
	std::multiset<std::string> mSaid;
	std::set<std::shared_ptr<Client>> mClients;
	std::atomic<size_t> mCount = 0;
};

#endif   // RUST_TESTS_ONLINE_RELAY_H
