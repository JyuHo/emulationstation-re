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

#include <algorithm>
#include <iterator>

bool DetailedContainer::anyComponentHasStoryBoardRunning()
{
	static const char* const NAMES[] = { "activate", "activateNext", "activatePrev", "deactivate", "deactivateNext", "deactivatePrev" };
	const auto comps = getComponents();
	return std::any_of(comps.cbegin(), comps.cend(), [](GuiComponent* comp)
	    { return comp->isAnimationPlaying(0) || std::any_of(std::cbegin(NAMES), std::cend(NAMES), [comp](const char* name)
		                                            { return comp->isStoryBoardRunning(name); }); });
}

bool DetailedContainer::anyComponentHasStoryBoard()
{
	const auto comps = getComponents();
	return std::any_of(comps.cbegin(), comps.cend(), [](GuiComponent* comp)
	    {
		const EsStories stories = storiesOf(comp);
		return es_details_has_activation(&stories); });
}
