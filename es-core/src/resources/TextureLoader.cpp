#include "resources/TextureDataManager.h"

#include "resources/TextureData.h"

#include <algorithm>

// Worker pool that decodes textures off the main thread. Each request is kept
// in both a queue and a set: the queue preserves load order while the set makes
// duplicate checks and removals O(log n). Items being decoded move to
// mProcessingTextureDataQ so they cannot be queued twice.
TextureLoader::TextureLoader(TextureDataManager* mgr)
    : mExit(false)
{
	int num_threads = std::thread::hardware_concurrency() / 2;
	if (num_threads < 2)
		num_threads = 2;

	for (int i = 0; i < num_threads; i++)
		mThreads.push_back(std::thread(&TextureLoader::threadProc, this));
}

TextureLoader::~TextureLoader()
{
	// Just abort any waiting texture
	clearQueue();

	// Exit the thread
	mExit = true;
	mEvent.notify_all();

	for (std::thread& t : mThreads)
		t.join();
}

void TextureLoader::threadProc()
{
	while (true)
	{
		// Wait for an event to say there is something in the queue
		std::unique_lock<std::mutex> lock(mLoaderLock);
		mEvent.wait(lock, [this]()
		    { return !paused && (mExit || !mTextureDataQ.empty()); });

		if (mExit)
			break;

		if (!mTextureDataQ.empty())
		{
			std::shared_ptr<TextureData> textureData = mTextureDataQ.front();

			mTextureDataQ.pop_front();
			mTextureDataQSet.erase(textureData);

			if (textureData && !textureData->isLoaded())
			{
				mProcessingTextureDataQ.insert(textureData);

				lock.unlock();

				try
				{
					if (!textureData->load())
						textureData->delayNextTry();
				}
				catch (...)
				{
				}

				lock.lock();

				mProcessingTextureDataQ.erase(textureData);
			}

			lock.unlock();
		}
	}
}

std::atomic<bool> TextureLoader::paused = false;

void TextureLoader::load(std::shared_ptr<TextureData> textureData)   // NOLINT
{
	std::unique_lock<std::mutex> lock(mLoaderLock);

	// Make sure it's not already loaded, nor impossible to read
	if (textureData->isLoaded() || textureData->isDelayed())
		return;

	// If is is currently loading, don't add again
	if (mProcessingTextureDataQ.find(textureData) != mProcessingTextureDataQ.cend())
		return;

	// Remove it from the queue if it is already there
	if (mTextureDataQSet.erase(textureData) > 0)
	{
		auto tx = std::find(mTextureDataQ.cbegin(), mTextureDataQ.cend(), textureData);
		if (tx != mTextureDataQ.cend())
			mTextureDataQ.erase(tx);
	}

	// Put it on the start of the queue as we want the newly requested textures to load first
	mTextureDataQ.push_front(textureData);
	mTextureDataQSet.insert(textureData);

	mEvent.notify_one();
}

bool TextureLoader::remove(std::shared_ptr<TextureData> textureData)   // NOLINT
{
	// Just remove it from the queue so we don't attempt to load it
	std::unique_lock<std::mutex> lock(mLoaderLock);

	if (mTextureDataQSet.erase(textureData) > 0)
	{
		auto tx = std::find(mTextureDataQ.cbegin(), mTextureDataQ.cend(), textureData);
		if (tx != mTextureDataQ.cend())
			mTextureDataQ.erase(tx);

		return true;
	}

	return false;
}

void TextureLoader::clearQueue()
{
	std::unique_lock<std::mutex> lock(mLoaderLock);

	// Just abort any waiting texture
	mTextureDataQSet.clear();
	mTextureDataQ.clear();
}

int TextureLoader::getQueueSize()
{
	std::unique_lock<std::mutex> lock(mLoaderLock);
	return mTextureDataQSet.size() + mProcessingTextureDataQ.size();
}
