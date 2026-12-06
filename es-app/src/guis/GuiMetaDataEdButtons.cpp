#include "guis/GuiMetaDataEd.h"

#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"
#include "PlatformId.h"
#include "Window.h"

// The button row always offers save and cancel; scrape is hidden on platforms
// that opt out of scraping and delete only exists when a delete callback is set.
void GuiMetaDataEd::setupButtons()
{
	std::vector<std::shared_ptr<ButtonComponent>> buttons;

	// Save closes the editor only when the save did not open a confirmation box.
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("SAVE"), _("SAVE"), [this]
	    { if (save()) { delete this; } }));

	// Scraping is meaningless on the ignore platform.
	if (!mScraperParams.system->hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("SCRAPE"), _("SCRAPE"), std::bind(&GuiMetaDataEd::fetch, this)));

	// Deleting the file is irreversible, so it gets its own confirmation box.
	if (mDeleteFunc)
	{
		auto deleteFileAndSelf = [this]
		{ mDeleteFunc(); delete this; };
		auto deleteBtnFunc = [this, deleteFileAndSelf]
		{ mWindow->pushGui(new GuiMsgBox(mWindow, _("THIS WILL DELETE THE ACTUAL GAME FILE(S)!\nARE YOU SURE?"), _("YES"), deleteFileAndSelf, _("NO"), nullptr)); };
		buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("DELETE"), _("DELETE"), deleteBtnFunc));
	}

	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CANCEL"), _("CANCEL"), [this]
	    { delete this; }));

	mButtons = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtons, Vector2i(0, 2), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP);
}

void GuiMetaDataEd::setupNavigation()
{
	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		if (config->isMappedLike("down", input))
		{
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		}

		if (config->isMappedLike("up", input))
		{
			mList->setCursorIndex(mList->size() - 1);
			mGrid.moveCursor(Vector2i(0, 1));
			return true;
		}

		return false; });
}
