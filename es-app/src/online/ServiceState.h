#pragma once
#ifndef ES_APP_ONLINE_SERVICE_STATE_H
#define ES_APP_ONLINE_SERVICE_STATE_H

#include <string>

// How each online service is set, in a few words: the account that is used, or what is missing
namespace ServiceState
{
	std::string online();
	std::string challenges();
	std::string achievements();
	std::string netplay();
	std::string romm();
}   // namespace ServiceState

#endif   // ES_APP_ONLINE_SERVICE_STATE_H
