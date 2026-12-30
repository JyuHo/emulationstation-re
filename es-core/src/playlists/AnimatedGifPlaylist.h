#pragma once
#include "components/ImageComponent.h"

struct EsGifPlaylist;

class AnimatedGifPlaylist : public IPlaylist
{
public:
	AnimatedGifPlaylist(const std::string& fileName, int totalFrames, int delay);
	~AnimatedGifPlaylist() override;

	std::string getNextItem() override;
	int getDelay() override;
	bool getRotateOnShow() override;

private:
  EsGifPlaylist* mState;
};
