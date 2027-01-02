#pragma once
#ifndef ES_APP_VERSUS_ONLINE_PLAY_HOST_H
#define ES_APP_VERSUS_ONLINE_PLAY_HOST_H

struct EsOnlinePlayHost;

// What the matches on the internet, in Rust, need from the rest of ES
namespace OnlinePlayHost
{
	const EsOnlinePlayHost* get();
}

#endif   // ES_APP_VERSUS_ONLINE_PLAY_HOST_H
