#include "online_relay.h"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <chrono>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

namespace
{
	std::string valueOf(const std::string& path, const std::string& name)
	{
		const size_t start = path.find(name + "=");
		if (start == std::string::npos)
			return "";
		const size_t value = start + name.size() + 1;
		return path.substr(value, path.find_first_of("& ", value) - value);
	}

	std::string hex(const std::string& bytes)
	{
		constexpr std::string_view digits = "0123456789abcdef";
		std::string text;
		for (const unsigned char byte : bytes)
			text.append({ digits[byte >> 4], digits[byte & 15] });
		return text;
	}

	bool isHello(const std::string& message)
	{
		return message.starts_with('\x01');
	}
}   // namespace

bool OnlineRelay::start(int port)
{
	const int listener = socket(AF_INET, SOCK_STREAM, 0);
	const int yes = 1;
	setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	address.sin_port = htons(static_cast<uint16_t>(port));
	if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || listen(listener, 16) != 0)
		return false;
	std::thread([this, listener]
	    {
		    for (int handle = accept(listener, nullptr, nullptr); handle >= 0; handle = accept(listener, nullptr, nullptr))
			    std::thread([this, handle]
			        {
				        serve(handle);
				        close(handle); })
			        .detach(); })
	    .detach();   // until the end of the program
	return true;
}

void OnlineRelay::prepare(const Plan& plan)
{
	const std::scoped_lock lock(mMutex);
	mPlan = plan;
}

std::multiset<std::string> OnlineRelay::take()
{
	const std::scoped_lock lock(mMutex);
	return std::exchange(mSaid, {});
}

void OnlineRelay::note(const std::string& text)
{
	const std::scoped_lock lock(mMutex);
	mSaid.insert(text);
}

// The header of the request is always in the address that ES asks: what matters is there
void OnlineRelay::serve(int handle)
{
	const int yes = 1;
	setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
	const std::string header = readHeader(handle);
	Plan plan;
	{
		const std::scoped_lock lock(mMutex);
		plan = mPlan;
	}
	std::istringstream lines(header);
	for (std::string line; std::getline(lines, line);)
		if (line.starts_with("GET ") || line.starts_with("x-versus-token") || line.starts_with("User-Agent"))
			note("asks " + line.substr(0, line.find('\r')));

	while (plan.isSilent && !canRead(handle, 50))   // until ES leaves
		continue;
	if (plan.isSilent)
		return;
	if (plan.refusal != 0)
	{
		const std::string answer = "HTTP/1.1 " + std::to_string(plan.refusal) + " No\r\nContent-Length: 2\r\nConnection: close\r\n\r\nno";
		send(handle, answer.data(), answer.size(), MSG_NOSIGNAL);
		canRead(handle, 200);
		return;
	}
	const std::string answer = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: made-up\r\n\r\n";
	send(handle, answer.data(), answer.size(), MSG_NOSIGNAL);

	const auto client = std::make_shared<Client>(handle, valueOf(header, "room"), valueOf(header, "side"));
	++mCount;
	if (plan.joinsPlayers)
		meet(client);
	else
		play(*client, plan);
	--mCount;
}

// The other ES of the same match
std::shared_ptr<OnlineRelay::Client> OnlineRelay::other(const Client& client)
{
	const std::scoped_lock lock(mMutex);
	return find(client);
}

// In one go: when two players come at once, only the last one finds the other, and they are told once
std::shared_ptr<OnlineRelay::Client> OnlineRelay::arrive(const std::shared_ptr<Client>& client)
{
	const std::scoped_lock lock(mMutex);
	mClients.insert(client);
	return find(*client);
}

std::shared_ptr<OnlineRelay::Client> OnlineRelay::find(const Client& client) const
{
	const auto found = std::ranges::find_if(mClients, [&client](const auto& item)
	    { return item->room == client.room && item->side != client.side; });
	return found != mClients.end() ? *found : nullptr;
}

void OnlineRelay::meet(const std::shared_ptr<Client>& client)
{
	if (const auto friendOfClient = arrive(client); friendOfClient != nullptr)
	{
		write(*client, Text, "both");
		write(*friendOfClient, Text, "both");
	}
	relay(client);
	{
		const std::scoped_lock lock(mMutex);
		mClients.erase(client);
	}
	if (const auto friendOfClient = other(*client); friendOfClient != nullptr)
		write(*friendOfClient, Text, "alone");
}

void OnlineRelay::relay(const std::shared_ptr<Client>& client)
{
	for (Frame message; read(client->handle, message) && message.kind != Close;)
	{
		if (isHello(message.content) || message.kind != Packets)
			noteMessage(*client, message);
		if (const auto friendOfClient = other(*client); friendOfClient != nullptr && message.kind == Packets)
			write(*friendOfClient, Packets, message.content);
	}
}

// Nobody is there: the lines come one after the other, and wait for what ES says
void OnlineRelay::play(Client& client, const Plan& plan)
{
	int hellos = 0;
	auto line = plan.lines.cbegin();
	while (true)
	{
		for (; line != plan.lines.cend() && hellos >= line->hellos; ++line)
		{
			if (line->ends)
				return;
			write(client, line->kind, line->content, line->parts);
		}
		Frame message;
		if (!read(client.handle, message) || message.kind == Close)
			return;
		noteMessage(client, message);
		hellos += isHello(message.content) ? 1 : 0;
	}
}

// ES says that it is still there from time to time: once is enough
void OnlineRelay::noteMessage(const Client& client, const Frame& message)
{
	const std::string text = client.side + " says " + std::to_string(message.kind) + " " + hex(message.content);
	const std::scoped_lock lock(mMutex);
	if (message.kind == Packets || !mSaid.contains(text))
		mSaid.insert(text);
}

bool OnlineRelay::canRead(int handle, int milliseconds)
{
	pollfd way = { handle, POLLIN, 0 };
	return poll(&way, 1, milliseconds) > 0;
}

std::string OnlineRelay::readHeader(int handle)
{
	std::string header;
	for (std::string byte; !header.ends_with("\r\n\r\n") && read(handle, byte, 1);)
		header += byte;
	return header;
}

bool OnlineRelay::read(int handle, std::string& bytes, size_t size)
{
	bytes.assign(size, '\0');
	for (size_t done = 0; done < size;)
	{
		const ssize_t more = recv(handle, bytes.data() + done, size - done, 0);
		if (more <= 0)
			return false;
		done += static_cast<size_t>(more);
	}
	return true;
}

// A whole message: a client can cut it, and always masks it
bool OnlineRelay::read(int handle, Frame& message)
{
	message = {};
	message.kind = 0;
	do
	{
		std::string head;
		if (!read(handle, head, 2))
			return false;
		const auto first = static_cast<unsigned char>(head[0]);
		size_t size = static_cast<unsigned char>(head[1]) & 127;
		const size_t more = size == 126 ? 2 : (size == 127 ? 8 : 0);
		std::string length;
		if (!read(handle, length, more))
			return false;
		for (size_t index = 0; index < more; ++index)
			size = (index == 0 ? 0 : size << 8) + static_cast<unsigned char>(length[index]);
		std::string mask;
		std::string content;
		if (!read(handle, mask, 4) || !read(handle, content, size))
			return false;
		for (size_t index = 0; index < size; ++index)
			content[index] = static_cast<char>(content[index] ^ mask[index % 4]);
		message.isLast = (first & 128) != 0;
		message.kind = (first & 15) != 0 ? first & 15 : message.kind;
		message.content += content;
	} while (!message.isLast);
	return true;
}

void OnlineRelay::write(Client& client, int kind, const std::string& content, int parts)
{
	const std::scoped_lock lock(client.writing);
	const size_t count = std::max<size_t>(1, static_cast<size_t>(parts));
	const size_t part = (content.size() + count - 1) / count;
	for (size_t index = 0; index < count; ++index)
	{
		const std::string bytes = content.substr(std::min(index * part, content.size()), part);
		std::string frame(1, static_cast<char>((index == 0 ? kind : 0) | (index + 1 == count ? 128 : 0)));
		if (bytes.size() < 126)
			frame += static_cast<char>(bytes.size());
		else
			frame.append({ static_cast<char>(126), static_cast<char>(bytes.size() >> 8), static_cast<char>(bytes.size() & 255) });
		frame += bytes;
		send(client.handle, frame.data(), frame.size(), MSG_NOSIGNAL);
	}
}
