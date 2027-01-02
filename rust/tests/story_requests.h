#pragma once
#ifndef RUST_TESTS_STORY_REQUESTS_H
#define RUST_TESTS_STORY_REQUESTS_H

#include <map>
#include <mutex>
#include <set>
#include <string>

// The requests that ES makes in a story, written when it makes them: it can stop one before the server gets it
class StoryRequests
{
  public:
	static constexpr int URL = 10002;

	std::string server;   // http://127.0.0.1:port

	void set(void* handle, int option, void* value);

	// Notes the request. https://site/page becomes http://127.0.0.1:port/times/site/page, where "times" is how many
	// times it was already made: nothing leaves this computer
	std::string send(void* handle);

	// Those of this step, and forgets them. Several can be made at the same time: they have no order
	std::multiset<std::string> take();

	static StoryRequests& all();

  private:
	struct Request
	{
		std::string address;
		std::string content;
		std::string options;
		size_t size = 0;
	};

	std::mutex mMutex;
	std::map<void*, Request> mPrepared;
	std::multiset<std::string> mSent;
	std::map<std::string, int> mCounts;
};

#endif   // RUST_TESTS_STORY_REQUESTS_H
