#pragma once
#ifndef RUST_TESTS_ONLINE_SITE_H
#define RUST_TESTS_ONLINE_SITE_H

#include "services/httplib.h"

#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <string>

// The made-up pages of the servers of ES-ONLINE and of the challenges: each step says what they answer, in which order
class OnlineSite
{
  public:
	struct Reply
	{
		std::string body;
		int status = 200;
		bool cancels = false;    // the player gives up when ES asks this
		bool isSilent = false;   // nothing comes until the next step
	};

	// Gives its port, or 0
	int start();

	// Forgets what the step before did not ask
	void clear();

	// Once the replies of a page are given, it gives the last one
	void add(const std::string& page, const Reply& reply);

	std::atomic<bool> isCancelled{ false };

	// How many times a page was asked since clear()
	int asked(const std::string& page);

  private:
	void give(const httplib::Request& request, httplib::Response& answer);

	httplib::Server mServer;
	std::mutex mMutex;
	std::map<std::string, std::deque<Reply>> mReplies;
	std::map<std::string, int> mAsked;
	std::atomic<int> mStep{ 0 };
};

#endif   // RUST_TESTS_ONLINE_SITE_H
