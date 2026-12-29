#include "versus/VersusSocket.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/Sockets.h"
#include "versus/VersusServerAddress.h"

#include <array>
#include <cstdint>
#include <curl/curl.h>
#include <utility>

namespace
{
	int stopWhenCancelled(void* isCancelled, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
	{
		return static_cast<const std::atomic<bool>*>(isCancelled)->load() ? 1 : 0;
	}

	bool is(const curl_ws_frame& frame, unsigned int kind)
	{
		return (static_cast<unsigned int>(frame.flags) & kind) != 0;
	}
}   // namespace

VersusSocket::VersusSocket()
    : mCurl(curl_easy_init(), curl_easy_cleanup), mHeaders(nullptr, curl_slist_free_all)
{
}

bool VersusSocket::open(const std::string& path, const std::string& token, const std::atomic<bool>& isCancelled, std::string& error)
{
	CURL* curl = mCurl.get();
	if (!token.empty())
		mHeaders.reset(curl_slist_append(nullptr, ("x-versus-token: " + token).c_str()));
	const std::string url = VersusServerAddress::socket() + path;
	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
#ifdef _WIN32
	curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));   // the certificates of Windows
#endif
	curl_easy_setopt(curl, CURLOPT_CONNECT_ONLY, 2L);   // up to the answer of the server
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, mHeaders.get());
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "EmulationStation-RE");
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 5000L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 10000L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_TCP_NODELAY, 1L);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, stopWhenCancelled);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &isCancelled);

	const CURLcode result = curl_easy_perform(curl);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
	long status = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	curl_socket_t socket = CURL_SOCKET_BAD;
	curl_easy_getinfo(curl, CURLINFO_ACTIVESOCKET, &socket);
	if (result == CURLE_OK && status == 101 && socket != CURL_SOCKET_BAD)
	{
		mSocket = static_cast<int>(socket);
		return true;
	}
	if (!isCancelled)
	{
		// an old libcurl has no WebSocket
		LOG(LogWarning) << "Versus: relay: " << status << " " << curl_easy_strerror(result);
		error = VersusServerAddress::explain(status);
	}
	return false;
}

bool VersusSocket::sendAs(const std::string& message, unsigned int kind)
{
	constexpr int patience = 1000;
	size_t done = 0;
	do
	{
		size_t sent = 0;
		const CURLcode result = curl_ws_send(mCurl.get(), message.data() + done, message.size() - done, &sent, 0, kind);
		done += sent;
		if (result == CURLE_OK)
			continue;
		pollfd way = Sockets::toWrite(mSocket);
		if (result != CURLE_AGAIN || Sockets::wait(&way, 1, patience) <= 0)
			return false;
	} while (done < message.size());
	return true;
}

bool VersusSocket::send(const std::string& message)
{
	return sendAs(message, CURLWS_BINARY);
}

bool VersusSocket::keepAlive()
{
	return sendAs("es", CURLWS_PING);
}

VersusSocket::Message VersusSocket::receive()
{
	std::array<char, 8192> buffer;
	while (true)
	{
		size_t length = 0;
		const curl_ws_frame* frame = nullptr;
		const CURLcode result = curl_ws_recv(mCurl.get(), buffer.data(), buffer.size(), &length, &frame);
		if (result == CURLE_AGAIN)
			return {};
		if (result != CURLE_OK || frame == nullptr)
			return { Message::Kind::Closed, "" };
		if (is(*frame, CURLWS_PING) || is(*frame, CURLWS_PONG))
			continue;
		mPart.append(buffer.data(), length);
		if (frame->bytesleft > 0 || is(*frame, CURLWS_CONT))
			continue;

		const auto kind = is(*frame, CURLWS_CLOSE) ? Message::Kind::Closed : is(*frame, CURLWS_TEXT) ? Message::Kind::Text
		                                                                                             : Message::Kind::Packets;
		return { kind, std::exchange(mPart, "") };
	}
}

void VersusSocket::wait(int other, int milliseconds) const
{
	std::array<pollfd, 2> ways = { Sockets::toRead(mSocket), Sockets::toRead(other) };
	Sockets::wait(ways.data(), ways.size(), milliseconds);
}

// The numbers of relay.rs, in the server
std::string VersusSocket::explain(const std::string& reason)
{
	const int code = reason.size() < 2 ? 0 : static_cast<uint8_t>(reason[0]) * 256 + static_cast<uint8_t>(reason[1]);
	switch (code)
	{
	case 4001:
		return VersusServerAddress::explain(503);
	case 4000:
	case 4002:
		return _("This match already has two players.");
	case 4003:
		return _("Nobody came. Start the match again.");
	default:
		return _("The connection with the server was lost.");
	}
}
