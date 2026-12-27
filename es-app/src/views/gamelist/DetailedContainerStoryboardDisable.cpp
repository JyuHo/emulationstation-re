// Disables a component and its children once its deactivation animation is
// finished, so hidden elements no longer receive input or redraw.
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

void DetailedContainer::disableComponent(GuiComponent* comp)
{
	if (comp == nullptr)
		return;

	if (mVideo == comp)
	{
		mVideo->setImage("");
		mVideo->setVideo("");
	}
	if (mImage == comp)
		mImage->setImage("");
	if (mThumbnail == comp)
		mThumbnail->setImage("");
	if (mFlag == comp)
		mFlag->setImage("");

	for (const auto& badge : mBadges)
		if (badge.component == comp)
			badge.component->setVisible(false);

	for (const auto& picture : mPictures)
		if (picture.component == comp)
			picture.component->setImage("");
}
