#include "online_site.h"

#include <chrono>
#include <thread>

int OnlineSite::start()
{
	const auto give = [this](const httplib::Request& request, httplib::Response& answer)
	{ this->give(request, answer); };
	mServer.Get(".*", give);
	mServer.Post(".*", give);
	mServer.new_task_queue = []
	{ return new httplib::ThreadPool(32); };   // a page that does not answer keeps one
	const int port = mServer.bind_to_any_port("127.0.0.1");
	std::thread([this]
	    { mServer.listen_after_bind(); })
	    .detach();   // it runs until the end
	while (!mServer.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	return port;
}

void OnlineSite::clear()
{
	const std::scoped_lock lock(mMutex);
	mReplies.clear();
	mAsked.clear();
	isCancelled = false;
	++mStep;
}

void OnlineSite::add(const std::string& page, const Reply& reply)
{
	const std::scoped_lock lock(mMutex);
	mReplies[page].push_back(reply);
}

int OnlineSite::asked(const std::string& page)
{
	const std::scoped_lock lock(mMutex);
	return mAsked[page];
}

void OnlineSite::give(const httplib::Request& request, httplib::Response& answer)
{
	// /times/site/page: see story_requests.h
	const std::string page = request.target.substr(request.target.find('/', request.target.find('/', 1) + 1));
	const int step = mStep;
	Reply reply{ "", 404 };
	{
		const std::scoped_lock lock(mMutex);
		++mAsked[page];
		if (auto& replies = mReplies[page]; !replies.empty())
		{
			reply = replies.front();
			if (replies.size() > 1)
				replies.pop_front();
		}
	}
	if (reply.cancels)
		isCancelled = true;
	while ((reply.isSilent || reply.cancels) && step == mStep)
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	answer.status = reply.status;
	answer.set_content(reply.body, "application/json");
}
