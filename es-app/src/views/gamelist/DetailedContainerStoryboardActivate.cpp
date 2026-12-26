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

namespace
{
	const char* nameOf(EsStory story)
	{
		switch (story)
		{
		case EsStory::Activate:
			return "activate";
		case EsStory::ActivateNext:
			return "activateNext";
		case EsStory::ActivatePrevious:
			return "activatePrev";
		case EsStory::Deactivate:
			return "deactivate";
		case EsStory::DeactivateNext:
			return "deactivateNext";
		case EsStory::DeactivatePrevious:
			return "deactivatePrev";
		case EsStory::Open:
			return "open";
		default:
			return "";
		}
	}
}   // namespace

EsStories DetailedContainer::storiesOf(GuiComponent* comp)
{
	const auto has = [comp](EsStory story)
	{ return comp->storyBoardExists(nameOf(story)); };
	return {
		.activate = has(EsStory::Activate),
		.activateNext = has(EsStory::ActivateNext),
		.activatePrevious = has(EsStory::ActivatePrevious),
		.deactivate = has(EsStory::Deactivate),
		.deactivateNext = has(EsStory::DeactivateNext),
		.deactivatePrevious = has(EsStory::DeactivatePrevious),
		.open = has(EsStory::Open),
		.unnamed = has(EsStory::Unnamed),
		.isUnnamedChosen = comp->hasStoryBoard("", true)
	};
}

void DetailedContainer::handleStoryBoard(GuiComponent* comp, bool activate, int moveBy, bool recursive)
{
	const EsStories stories = storiesOf(comp);
	const EsStory story = es_details_story(&stories, activate, moveBy);
	if (story != EsStory::None)
	{
		comp->deselectStoryboard(activate);
		comp->selectStoryboard(nameOf(story));

		if (comp->isShowing() && story == EsStory::Unnamed)
			comp->onShow();
		else if (comp->isShowing())
			comp->startStoryboard();
	}

	if (!recursive)
		return;

	for (auto child : comp->enumerateExtraChildrens())
		handleStoryBoard(child, activate, moveBy, false);
}
