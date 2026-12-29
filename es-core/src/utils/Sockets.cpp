#include "utils/Sockets.h"

#include <unistd.h>

int Sockets::openBroadcast()
{
	const int result = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
	if (result < 0)
		return -1;

	const int isBroadcast = 1;
	setsockopt(result, SOL_SOCKET, SO_BROADCAST, &isBroadcast, sizeof(isBroadcast));
	return result;
}

void Sockets::close(int socket)
{
	::close(socket);
}

int Sockets::wait(pollfd* sockets, size_t count, int milliseconds)
{
	return poll(sockets, count, milliseconds);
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
