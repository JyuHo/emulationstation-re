#pragma once
#include "components/ImageComponent.h"

struct EsM3uPlaylist;

class M3uPlaylist : public IPlaylist
{
public:
  M3uPlaylist(const std::string& fileName);
  ~M3uPlaylist() override;

  std::string getNextItem() override;
  int getDelay() override;
  bool getRotateOnShow() override;

private:
  EsM3uPlaylist* mState;
};
