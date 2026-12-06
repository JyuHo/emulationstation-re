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

void DetailedContainer::updateAppearance(bool state, bool isClearing, int moveBy, bool isDeactivating, bool mediaOnly)
{
	if (state && !isClearing && !mediaOnly)
	{
		for (auto comp : getComponents())
			handleStoryBoard(comp, true, moveBy);
	}

	// We're clearing / populating : don't setup fade animations
	if (!state && isClearing)
	{
		resetThemedExtras();

		for (auto comp : getComponents())
		{
			comp->cancelAnimation(0);
			disableComponent(comp);
		}

		return;
	}

	if (state == mState)
		return;

	mState = state;

	bool fadeOut = !state;

	std::vector<GuiComponent*> comps = getComponents();
	for (auto comp : comps)
	{
		if (fadeOut && isDeactivating && hasActivationStoryboard(comp, false, true))
		{
			handleStoryBoard(comp, false, moveBy);
		}
		else if (fadeOut && isDeactivating && !hasActivationStoryboard(comp))
		{
			comp->deselectStoryboard();
			comp->setOpacity(0);
			disableComponent(comp);
		}
		else
		{
			if (fadeOut)
				comp->enableStoryboardProperty("opacity", false);
			else
				comp->deselectStoryboard(false);

			comp->cancelAnimation(0);

			unsigned char initialOpacity = fadeOut ? comp->getOpacity() : 255;

			auto func = [comp, initialOpacity](float t)
			{
				comp->setOpacity((unsigned char)(Math::lerp(0.0f, 1.0f, t) * initialOpacity));   // 255
			};

			comp->setAnimation(new LambdaAnimation(func, fadeOut && isDeactivating ? 500 : 250), 0, [this, comp, fadeOut]
			    {
				    if (fadeOut)
				    {
					    comp->enableStoryboardProperty("opacity", true);
					    comp->deselectStoryboard(true);
					    comp->setOpacity(0);
					    disableComponent(comp);
				    } }, fadeOut);
		}
	}
}
