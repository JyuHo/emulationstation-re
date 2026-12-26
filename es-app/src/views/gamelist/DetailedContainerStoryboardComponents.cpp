// Returns the component list used by the storyboard and fade logic, in the
// order the container wants them animated. The list is rebuilt on demand so
// theme changes and dynamically loaded extras are always taken into account.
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

std::vector<GuiComponent*> DetailedContainer::getComponents()
{
	std::vector<GuiComponent*> comps;

	for (const auto& lbl : getMetaComponents())
		if (lbl.component != nullptr)
			comps.push_back(lbl.component);

	const auto add = [&comps](GuiComponent* component)
	{
		if (component != nullptr)
			comps.push_back(component);
	};
	add(mVideo);
	add(mImage);
	add(mThumbnail);
	add(mFlag);
	for (const auto& badge : mBadges)
		add(badge.component);
	for (const auto& picture : mPictures)
		add(picture.component);

	comps.push_back(&mDescription);
	comps.push_back(&mName);
	comps.push_back(&mRating);

	for (auto lbl : getMetaComponents())
		if (lbl.label != nullptr)
			comps.push_back(lbl.label);

	for (auto extra : mThemeExtras)
		comps.push_back(extra);

	return comps;
}
