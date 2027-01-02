#pragma once
#ifndef ES_APP_VERSUS_VERSUS_OFFER_H
#define ES_APP_VERSUS_VERSUS_OFFER_H

#include <atomic>
#include <cstdint>

// What the player answers when an opponent was found in the background. As Reply, in rust/es-utils/src/online_play/wait.rs
enum class VersusReply : uint8_t
{
	None,
	Yes,
	No,
	Late   // written by who waits for the answer
};
using VersusAnswer = std::atomic<VersusReply>;

#endif   // ES_APP_VERSUS_VERSUS_OFFER_H
