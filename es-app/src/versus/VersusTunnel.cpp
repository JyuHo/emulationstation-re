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
	Way way{ { nullptr, es_versus_close_tunnel }, 0, -1 };
	way.tunnel.reset(es_versus_open_tunnel(&way.port, &way.socket));
	std::string room;
	es_versus_relay_room(view(code.text), &room, Utils::RustText::append);
	if (way.tunnel == nullptr || room.empty())
		return nullptr;
	return std::shared_ptr<VersusTunnel>(new VersusTunnel(std::move(way), "/v1/relay?room=" + room + "&side=" + (isHost ? "host" : "join")));
}

VersusTunnel::VersusTunnel(Way way, std::string path)
    : mTunnel(std::move(way.tunnel)), mPort(way.port), mSocket(way.socket), mPath(std::move(path)), mThread([this]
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
	const int wait = es_versus_gather(mTunnel.get(), &packets, Utils::RustText::append);
	if (!packets.empty())
		messages.push_back(std::move(packets));
	for (const std::string& message : messages)
	{
		if (server.send(message))
			continue;
		mMail.close(VersusSocket::explain(""));
		return false;
	}
	server.wait(mSocket, wait);
	return receive(server);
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
			return false;
		}
		if (message.kind == Kind::Text)
			mMail.meet(message.content == "both");   // the server says when the other player comes and goes
		else if (es_versus_read_hello(view(message.content), &hello))
			mMail.setHello(message.content);
		else
			es_versus_receive(mTunnel.get(), view(message.content));
	}
	return true;
}
