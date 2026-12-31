// Zaparoo integration: checks whether the local Zaparoo service answers on its
// health endpoint and writes a game name to the currently connected NFC card.
// The availability probe is cached because the startup check and the game
// options menu both query it; invalidateCache() forces the next caller to
// probe again.
// The asynchronous variant runs the probe on a detached thread and reports the
// result through a callback, keeping the UI responsive during the timeout.
// Writing a card uses the JSON-RPC readers.write method with a fresh request id.

#include "ZaparooSupport.h"
#include "HttpReq.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "Log.h"
#include <stdio.h>
#include <stdlib.h>
#include <mutex>
#include <thread>
#include "utils/Randomizer.h"

bool Zaparoo::mChecked = false;
bool Zaparoo::mAvailable = false;

static std::mutex mZaparooLock;

void Zaparoo::checkZaparooEnabledAsync(const std::function<void(bool enabled)>& func)
{
	std::thread([func]()
	{
		bool enabled = isZaparooEnabled(3000);
		if (func)
			func(enabled);
	}).detach();
}

bool Zaparoo::isZaparooEnabled(long defaultDelay)
{
	std::unique_lock<std::mutex> lock(mZaparooLock);

	if (mChecked)
		return mAvailable;

	HttpReqOptions options;
	options.connectTimeout = defaultDelay;
	HttpReq req(Utils::RustText::text(es_zaparoo_health_url()), &options);

	if (req.wait())
	{
		std::string data = req.getContent();
		mAvailable = es_zaparoo_health_answer(Utils::RustText::view(data));
	}
	else
		mAvailable = false;

	mChecked = true;
	return mAvailable;
}

bool Zaparoo::writeZaparooCard(const std::string& name)
{	
	std::string uuid = Randomizer::generateUUID();
	LOG(LogInfo) << "Zaparoo::writeZaparooCard -> " << uuid;

	std::string body;
	es_zaparoo_write_body(Utils::RustText::view(uuid), Utils::RustText::view(name), &body, Utils::RustText::append);

	HttpReqOptions options;
	options.customHeaders = { Utils::RustText::text(es_zaparoo_write_header()) };
	options.dataToPost = body;

	HttpReq req(Utils::RustText::text(es_zaparoo_write_url()), &options);
	return req.wait();
}
