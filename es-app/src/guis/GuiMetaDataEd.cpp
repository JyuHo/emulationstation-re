#include "guis/GuiMetaDataEd.h"

#include <utility>

GuiMetaDataEd::GuiMetaDataEd(Window* window, MetaDataList* md, const std::vector<MetaDataDecl>& mdd, ScraperSearchParams scraperParams,
    const std::string& /*header*/, std::function<void()> saveCallback, std::function<void()> deleteFunc, FileData* file)
    : GuiComponent(window),
      mBackground(window, ":/frame.png"),
      mGrid(window, Vector2i(1, 3)),
      mScraperParams(std::move(scraperParams)),
      mMetaDataDecl(mdd),
      mMetaData(md),
      mSavedCallback(std::move(saveCallback)), mDeleteFunc(std::move(deleteFunc))
{
	// The editor is assembled from independent sections: the frame, one row per
	// metadata declaration, the action buttons and the cursor navigation.
	setupFrame();
	buildRows(file);
	setupButtons();
	setupNavigation();
	centerWindow();
}
