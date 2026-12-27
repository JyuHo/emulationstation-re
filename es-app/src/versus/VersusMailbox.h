#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MAILBOX_H
#define ES_APP_VERSUS_VERSUS_MAILBOX_H

#include <mutex>
#include <optional>
#include <string>
#include <vector>

// What the page of a match and the thread of its connection give to each other
class VersusMailbox
{
  public:
	// What the other player receives each time they come
	void offer(const std::string& hello);
	void send(const std::string& hello);

	// What the other player said last, once
	std::optional<std::string> takeHello();

	// False when the connection has ended, and "error" says why
	bool isOpen(std::string& error) const;

	// For the thread
	std::vector<std::string> takeToSend();
	void setHello(const std::string& hello);
	void meet(bool isThere);   // the other player came, or left
	void close(const std::string& error);

  private:
	mutable std::mutex mMutex;
	std::string mOffer;
	std::vector<std::string> mToSend;
	std::optional<std::string> mHello;
	std::optional<std::string> mError;
};

#endif   // ES_APP_VERSUS_VERSUS_MAILBOX_H
