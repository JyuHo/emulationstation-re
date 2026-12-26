#include "versus/VersusMailbox.h"

#include <utility>

void VersusMailbox::offer(const std::string& hello)
{
	const std::scoped_lock lock(mMutex);
	mOffer = hello;
}

void VersusMailbox::send(const std::string& hello)
{
	const std::scoped_lock lock(mMutex);
	mToSend.push_back(hello);
}

std::optional<std::string> VersusMailbox::takeHello()
{
	const std::scoped_lock lock(mMutex);
	return std::exchange(mHello, std::nullopt);
}

bool VersusMailbox::isOpen(std::string& error) const
{
	const std::scoped_lock lock(mMutex);
	error = mError.value_or("");
	return !mError.has_value();
}

std::vector<std::string> VersusMailbox::takeToSend()
{
	const std::scoped_lock lock(mMutex);
	return std::exchange(mToSend, {});
}

void VersusMailbox::setHello(const std::string& hello)
{
	const std::scoped_lock lock(mMutex);
	mHello = hello;
}

void VersusMailbox::meet(bool isThere)
{
	const std::scoped_lock lock(mMutex);
	mHello.reset();   // from who was there before
	if (isThere && !mOffer.empty())
		mToSend.push_back(mOffer);
}

void VersusMailbox::close(const std::string& error)
{
	const std::scoped_lock lock(mMutex);
	mError = error;
}
