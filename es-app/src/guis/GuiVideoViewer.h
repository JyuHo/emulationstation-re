#pragma once
#ifndef ES_APP_GUIS_GUI_VIDEO_VIEWER_H
#define ES_APP_GUIS_GUI_VIDEO_VIEWER_H

#include "GuiComponent.h"
#include "components/VideoVlcComponent.h"

#include <memory>
#include <string>

// Shows a video on the whole screen, until its end or until the user closes it
class GuiVideoViewer : public GuiComponent
{
  public:
	static void playVideo(Window* window, const std::string& path);

	bool input(InputConfig* config, Input input) override;

  private:
	GuiVideoViewer(Window* window, const std::string& path);

	VideoVlcComponent mVideo;
	std::shared_ptr<bool> mAlive = std::make_shared<bool>(true);   // the user can close it when the video ends
};

#endif   // ES_APP_GUIS_GUI_VIDEO_VIEWER_H
