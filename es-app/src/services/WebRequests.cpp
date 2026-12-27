#include "services/WebRequests.h"

#include "HttpReq.h"
#include "Log.h"
#include "utils/RustText.h"

#include <chrono>
#include <thread>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void give(const std::string& content, void* out, EsAppend append)
	{
		const EsText piece = view(content);
		append(out, piece.data, piece.length);
	}

	bool read(void*, EsText address, void* out, EsAppend append) noexcept
	{
		HttpReq request(text(address));
		const bool isRead = request.wait();
		give(isRead ? request.getContent() : request.getErrorMsg(), out, append);
		return isRead;
	}

	bool save(void*, EsText address, EsText file, void* follower, EsFollow follow, void* error, EsAppend append) noexcept
	{
		HttpReq request(text(address), text(file));
		while (request.status() == HttpReq::REQ_IN_PROGRESS)
		{
			follow(follower, { request.getPercent(), request.getPosition() });
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}

		const bool isSaved = request.status() == HttpReq::REQ_SUCCESS;
		if (!isSaved)
			give(request.getErrorMsg(), error, append);
		return isSaved;
	}

	void log(void*, EsWebLevel level, EsText line) noexcept
	{
		if (level == EsWebLevel::Error)
			LOG(LogError) << text(line);
		else if (level == EsWebLevel::Warning)
			LOG(LogWarning) << text(line);
		else
			LOG(LogInfo) << text(line);
	}
}   // namespace

EsWeb webRequests()
{
	return { nullptr, read, save, log };
}
