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

bool DetailedContainer::hasActivationStoryboard(GuiComponent* comp, bool checkActivate, bool checkDeactivate)
{
	if (checkDeactivate && (comp->storyBoardExists("deactivate") || comp->storyBoardExists("deactivateNext") || comp->storyBoardExists("deactivatePrev")))
		return true;

	if (checkActivate && (comp->storyBoardExists("activate") || comp->storyBoardExists("activateNext") || comp->storyBoardExists("activatePrev")))
		return true;

	return false;
}

bool DetailedContainer::anyComponentHasStoryBoardRunning()
{

	for (auto comp : getComponents())
		if (comp->isAnimationPlaying(0) ||
		    comp->isStoryBoardRunning("activate") ||
		    comp->isStoryBoardRunning("activateNext") ||
		    comp->isStoryBoardRunning("activatePrev") ||
		    comp->isStoryBoardRunning("deactivate") ||
		    comp->isStoryBoardRunning("deactivateNext") ||
		    comp->isStoryBoardRunning("deactivatePrev"))
			return true;

	return false;
}

bool DetailedContainer::anyComponentHasStoryBoard()
{
	for (auto comp : getComponents())
		if (hasActivationStoryboard(comp))
			return true;

	return false;
}
