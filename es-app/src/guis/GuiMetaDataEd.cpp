#include "guis/GuiMetaDataEd.h"

#include <utility>

GuiMetaDataEd::GuiMetaDataEd(Window* window, MetaDataList* md, ScraperSearchParams scraperParams, std::function<void()> saveCallback, std::function<void()> deleteFunc)
    : GuiComponent(window),
      mBackground(window, ":/frame.png"),
      mGrid(window, Vector2i(1, 3)),
      mScraperParams(std::move(scraperParams)),
      mMetaData(md),
      mSavedCallback(std::move(saveCallback)), mDeleteFunc(std::move(deleteFunc))
{
	setupFrame();
	setupRows();
	setupButtons();
	setupNavigation();
	centerWindow();
}
