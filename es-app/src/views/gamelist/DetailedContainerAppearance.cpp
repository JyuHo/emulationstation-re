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
#include "es_rust_ui_final_views.h"

void DetailedContainer::updateAppearance(bool state, bool isClearing, int moveBy, bool isDeactivating, bool mediaOnly)
{
	const EsDetailsChange change = es_details_change(mState, state, isClearing, mediaOnly);
	if (change.startsStories)
		for (auto comp : getComponents())
			handleStoryBoard(comp, true, moveBy);

	// We're clearing / populating : don't setup fade animations
	if (change.clears)
	{
		resetThemedExtras();
		for (auto comp : getComponents())
		{
			comp->cancelAnimation(0);
			disableComponent(comp);
		}
	}

	if (!change.moves)
		return;

	mState = state;
	for (auto comp : getComponents())
	{
		const EsStories stories = storiesOf(comp);
		switch (es_details_motion(&stories, state, isDeactivating))
		{
		case EsDetailsMotion::Story:
			handleStoryBoard(comp, false, moveBy);
			break;
		case EsDetailsMotion::Hide:
			comp->deselectStoryboard();
			comp->setOpacity(0);
			disableComponent(comp);
			break;
		case EsDetailsMotion::Fade:
			fade(comp, state, es_details_fade_time(state, isDeactivating));
			break;
		}
	}
}

void DetailedContainer::fade(GuiComponent* comp, bool comes, int time)
{
	if (comes)
		comp->deselectStoryboard(false);
	else
		comp->enableStoryboardProperty("opacity", false);

	comp->cancelAnimation(0);

	const unsigned char fullOpacity = es_final_fade_full_opacity(comes, comp->getOpacity());
	const auto show = [comp, fullOpacity](float t)
	{ comp->setOpacity((unsigned char)(Math::lerp(0.0f, 1.0f, t) * fullOpacity)); };
	const auto hide = [this, comp, comes]
	{
		if (comes)
			return;

		comp->enableStoryboardProperty("opacity", true);
		comp->deselectStoryboard(true);
		comp->setOpacity(0);
		disableComponent(comp);
	};
	comp->setAnimation(new LambdaAnimation(show, time), 0, hide, !comes);
}
