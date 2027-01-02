#include "story_requests.h"

#include <cstdarg>
#include <cstdint>
#include <dlfcn.h>
#include <utility>

namespace
{
	constexpr int HEADERS = 10023;
	constexpr int POST_SIZE = 30120;
	constexpr int POST_CONTENT = 10165;

	template <typename Function>
	Function* curl(const char* name)
	{
		return reinterpret_cast<Function*>(dlsym(RTLD_NEXT, name));
	}
}   // namespace

StoryRequests& StoryRequests::all()
{
	static StoryRequests requests;
	return requests;
}

void StoryRequests::set(void* handle, int option, void* value)
{
	const std::unique_lock<std::mutex> lock(mMutex);
	Request& request = mPrepared[handle];
	if (option == URL)
		request = { static_cast<const char*>(value), "", "", 0 };   // the handle can have the place of an old one
	else if (option == POST_SIZE)
		request.size = reinterpret_cast<size_t>(value);
	else if (option == POST_CONTENT)
		request.content.assign(static_cast<const char*>(value), request.size);
	else if (option == HEADERS)
	{
		struct Item   // curl_slist
		{
			const char* text;
			const Item* next;
		};
		for (const Item* item = static_cast<const Item*>(value); item != nullptr; item = item->next)
			request.options += std::string(" [") + item->text + "]";
	}
	else if (option < 10000)
		request.options += " " + std::to_string(option) + "=" + std::to_string(reinterpret_cast<intptr_t>(value));
	else if (option == 10018 || option == 10102 || option == 10319)
		request.options += " " + std::to_string(option) + "=" + static_cast<const char*>(value);
}

std::string StoryRequests::send(void* handle)
{
	const std::unique_lock<std::mutex> lock(mMutex);
	const Request request = mPrepared[handle];
	mPrepared.erase(handle);
	mSent.insert(request.address + request.options + (request.content.empty() ? "" : " " + request.content));
	const int times = mCounts[request.address + "\n" + request.content]++;
	const size_t start = request.address.find("://");
	return server + "/" + std::to_string(times) + "/" + (start == std::string::npos ? "no-site/" + request.address : request.address.substr(start + 3));
}

std::multiset<std::string> StoryRequests::take()
{
	const std::unique_lock<std::mutex> lock(mMutex);
	return std::exchange(mSent, {});
}

// All the requests of ES go through these two
extern "C" int curl_easy_setopt(void* handle, int option, ...)
{
	static auto* const real = curl<int(void*, int, ...)>("curl_easy_setopt");
	va_list values;
	va_start(values, option);
	void* const value = va_arg(values, void*);   // a pointer or a number, they have the same size
	va_end(values);
	StoryRequests::all().set(handle, option, value);
	return real(handle, option, value);
}

extern "C" int curl_multi_add_handle(void* multi, void* handle)
{
	static auto* const setOption = curl<int(void*, int, ...)>("curl_easy_setopt");
	static auto* const real = curl<int(void*, void*)>("curl_multi_add_handle");
	setOption(handle, StoryRequests::URL, StoryRequests::all().send(handle).c_str());
	return real(multi, handle);
}
