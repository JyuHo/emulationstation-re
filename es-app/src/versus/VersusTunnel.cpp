#include "versus/VersusTunnel.h"

#include "Log.h"
#include "es_rust.h"
#include "online/OnlineKey.h"
#include "online/OnlineProfile.h"
#include "utils/RustText.h"
#include "versus/VersusSocket.h"

#include <chrono>
#include <utility>

using Utils::RustText::view;

namespace
{
	// Empty for a player without a profile
	std::string ownToken()
	{
		std::string token;
		if (OnlineProfile::load())
			es_versus_token(view(OnlineKey::own()), &token, Utils::RustText::append);
		return token;
	}
}   // namespace

std::shared_ptr<VersusTunnel> VersusTunnel::open(const VersusCode& code, bool isHost)
{
	std::string room;
	es_versus_relay_room(view(code.text), &room, Utils::RustText::append);
	if (room.empty())
		return nullptr;
	return std::shared_ptr<VersusTunnel>(new VersusTunnel("/v1/relay?room=" + room + "&side=" + (isHost ? "host" : "join"), isHost));
}

VersusTunnel::VersusTunnel(std::string path, bool isHost)
    : mPath(std::move(path)), mIsHost(isHost), mThread([this]
                                                   { run(); })
{
}

VersusTunnel::~VersusTunnel()
{
	mStops = true;
	mThread.join();
}

// The thread
void VersusTunnel::run()
{
	constexpr auto quiet = std::chrono::seconds(30);

	VersusSocket server;
	std::string error;
	if (!server.open(mPath, ownToken(), mStops, error))
	{
		mMail.close(error);
		return;
	}
	auto alive = std::chrono::steady_clock::now();
	while (!mStops && exchange(server))
	{
		if (std::chrono::steady_clock::now() - alive < quiet)
			continue;
		alive = std::chrono::steady_clock::now();
		server.keepAlive();
	}
}

// One turn. False when the connection has ended.
bool VersusTunnel::exchange(VersusSocket& server)
{
	std::vector<std::string> messages = mMail.takeToSend();
	std::string packets;
	const int wait = mGame.gather(packets);
	if (!packets.empty())
		messages.push_back(std::move(packets));
	for (const std::string& message : messages)
	{
		if (server.send(message))
			continue;
		mMail.close(VersusSocket::explain(""));
		mGame.hangUp();
		return false;
	}
	server.wait(mGame.socket(), wait);
	return receive(server);
}

// The server says when the other player comes and goes
void VersusTunnel::meet(bool isThere)
{
	mMail.meet(isThere);
	if (!isThere)
		mGame.hangUp();
}

// Everything that has arrived
bool VersusTunnel::receive(VersusSocket& server)
{
	using Kind = VersusSocket::Message::Kind;
	for (auto message = server.receive(); message.kind != Kind::Nothing; message = server.receive())
	{
		EsVersusHello hello{};
		if (message.kind == Kind::Closed)
		{
			LOG(LogInfo) << "Versus: the server closed the relay";
			mMail.close(VersusSocket::explain(message.content));
			mGame.hangUp();
			return false;
		}
		if (message.kind == Kind::Text)
			meet(message.content == "both");
		else if (es_versus_read_hello(view(message.content), &hello))
			mMail.setHello(message.content);
		else
			mGame.receive(message.content);
	}
	return true;
}
