#include "utils/Sockets.h"

#include <thread>

int Sockets::openBroadcast()
{
	const SOCKET result = socket(AF_INET, SOCK_DGRAM, 0);
	if (result == INVALID_SOCKET)
		return -1;

	const BOOL isBroadcast = TRUE;
	setsockopt(result, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&isBroadcast), sizeof(isBroadcast));
	u_long isNonBlocking = 1;
	ioctlsocket(result, FIONBIO, &isNonBlocking);
	return static_cast<int>(result);
}

void Sockets::close(int socket)
{
	closesocket(socket);
}

// Windows refuses a list with nothing to wait for, where Linux waits until the end
int Sockets::wait(pollfd* sockets, size_t count, int milliseconds)
{
	bool hasSocket = false;
	for (size_t i = 0; i < count; ++i)
	{
		if (static_cast<int>(sockets[i].fd) < 0)
			sockets[i].fd = INVALID_SOCKET;
		hasSocket |= sockets[i].fd != INVALID_SOCKET;
	}
	if (hasSocket)
		return WSAPoll(sockets, static_cast<ULONG>(count), milliseconds);

	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
	return 0;
}

pollfd Sockets::toRead(int socket)
{
	pollfd result = {};
	result.fd = socket;
	result.events = POLLIN;
	return result;
}

pollfd Sockets::toWrite(int socket)
{
	pollfd result = {};
	result.fd = socket;
	result.events = POLLOUT;
	return result;
}
