#pragma once
#ifndef ES_CORE_UTILS_SOCKETS_H
#define ES_CORE_UTILS_SOCKETS_H

// The sockets of Linux and of Windows. A socket is an int for both: Windows only gives small numbers.

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#endif

namespace Sockets
{
	// To send packets to the local network and read the answers without waiting; -1 if it fails
	int openBroadcast();
	void close(int socket);

	pollfd toRead(int socket);
	pollfd toWrite(int socket);
	// How many of them are ready, 0 when the time is over, negative on an error
	int wait(pollfd* sockets, size_t count, int milliseconds);
}   // namespace Sockets

#endif   // ES_CORE_UTILS_SOCKETS_H
