// Starts or resets the activation storyboard of a component and, when
// recursive, of its children. Components without a matching storyboard keep
// their current state.
#include "DetailedContainer.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "LangParser.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "Window.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "utils/FileSystemUtil.h"
#include <set>
#include "BindingManager.h"

#include "components/VideoVlcComponent.h"

void DetailedContainer::handleStoryBoard(GuiComponent* comp, bool activate, int moveBy, bool recursive)
{
	if (moveBy > 0 && comp->storyBoardExists(activate ? "activateNext" : "deactivateNext"))
	{
		comp->deselectStoryboard(activate);
		comp->selectStoryboard(activate ? "activateNext" : "deactivateNext");

		if (comp->isShowing())
			comp->startStoryboard();
	}
	else if (moveBy < 0 && comp->storyBoardExists(activate ? "activatePrev" : "deactivatePrev"))
	{
		comp->deselectStoryboard(activate);
		comp->selectStoryboard(activate ? "activatePrev" : "deactivatePrev");

		if (comp->isShowing())
			comp->startStoryboard();
	}
	else if (moveBy != 0 && comp->storyBoardExists(activate ? "activate" : "deactivate"))
	{
		comp->deselectStoryboard(activate);
		comp->selectStoryboard(activate ? "activate" : "deactivate");

		if (comp->isShowing())
			comp->startStoryboard();
	}
	else if (activate && moveBy == 0 && comp->storyBoardExists("open"))
	{
		comp->deselectStoryboard();
		comp->selectStoryboard("open");

		if (comp->isShowing())
			comp->startStoryboard();
	}
	else if (activate && moveBy == 0 && comp->storyBoardExists("") && !comp->hasStoryBoard("", true))
	{
		comp->deselectStoryboard();
		comp->selectStoryboard();

		if (comp->isShowing())
			comp->onShow();
	}
	else if (activate && moveBy == 0 && comp->storyBoardExists("activate"))
	{
		comp->deselectStoryboard(activate);
		comp->selectStoryboard("activate");

		if (comp->isShowing())
			comp->startStoryboard();
	}

	if (!recursive)
		return;

	for (auto child : comp->enumerateExtraChildrens())
		handleStoryBoard(child, activate, moveBy, false);
}
