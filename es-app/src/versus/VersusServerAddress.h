#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SERVER_ADDRESS_H
#define ES_APP_VERSUS_VERSUS_SERVER_ADDRESS_H

#include <string>

// The matchmaking server: the official one, or the one of "global.versus.server"
namespace VersusServerAddress
{
	std::string page();     // https://
	std::string socket();   // the same, for a WebSocket: wss://

	// Why it refused a request, for the player
	std::string explain(long status);
}   // namespace VersusServerAddress

#endif   // ES_APP_VERSUS_VERSUS_SERVER_ADDRESS_H
