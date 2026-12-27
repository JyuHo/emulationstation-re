#pragma once
#ifndef ES_APP_GUIS_GUI_IMAGE_VIEWER_H
#define ES_APP_GUIS_GUI_IMAGE_VIEWER_H

#include "GuiComponent.h"
#include "Window.h"
#include "components/ImageGridComponent.h"
#include "guis/GuiVideoViewer.h"
#include "guis/ViewerDocument.h"
#include "utils/ThreadPool.h"

#include <memory>
#include <string>
#include <vector>

// Shows pictures, or the pages of a document, one by one on the whole screen
class GuiImageViewer : public GuiComponent
{
  public:
	static bool isDocument(const std::string& path);                                               // a PDF or a comic book
	static void showPdf(Window* window, const std::string& path);                                  // a comic book too
	static void showImage(Window* window, const std::string& path, bool zoomSingleFile = false);   // or a document
	static void showImages(Window* window, const std::vector<std::string>& images, const std::string& first = "");

	~GuiImageViewer() override;

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	GuiImageViewer(Window* window, bool linearSmooth);

	void addPages(const ViewerDocument& document, const std::string& firstPage);
	void zoom();

	ImageGridComponent<std::string> mGrid;   // its objects are the numbers of the pages, from 1
	std::shared_ptr<ThemeData> mTheme;
	ViewerDocument mDocument;
	std::shared_ptr<bool> mAlive = std::make_shared<bool>(true);   // for the pages that come once the viewer is closed
	std::unique_ptr<Utils::ThreadPool> mLoader;
};

#endif   // ES_APP_GUIS_GUI_IMAGE_VIEWER_H
