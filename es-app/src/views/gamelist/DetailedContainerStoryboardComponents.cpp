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

	if (mVideo != nullptr)
		comps.push_back(mVideo);
	if (mImage != nullptr)
		comps.push_back(mImage);
	if (mThumbnail != nullptr)
		comps.push_back(mThumbnail);
	if (mFlag != nullptr)
		comps.push_back(mFlag);
	if (mManual != nullptr)
		comps.push_back(mManual);
	if (mNoManual != nullptr)
		comps.push_back(mNoManual);
	if (mMap != nullptr)
		comps.push_back(mMap);
	if (mNoMap != nullptr)
		comps.push_back(mNoMap);
	if (mSaveState != nullptr)
		comps.push_back(mSaveState);
	if (mNoSaveState != nullptr)
		comps.push_back(mNoSaveState);
	if (mKidGame != nullptr)
		comps.push_back(mKidGame);
	if (mNotKidGame != nullptr)
		comps.push_back(mNotKidGame);
	if (mGunGame != nullptr)
		comps.push_back(mGunGame);
	if (mNotGunGame != nullptr)
		comps.push_back(mNotGunGame);
	if (mWheelGame != nullptr)
		comps.push_back(mWheelGame);
	if (mNotWheelGame != nullptr)
		comps.push_back(mNotWheelGame);
	if (mTrackballGame != nullptr)
		comps.push_back(mTrackballGame);
	if (mNotTrackballGame != nullptr)
		comps.push_back(mNotTrackballGame);
	if (mSpinnerGame != nullptr)
		comps.push_back(mSpinnerGame);
	if (mNotSpinnerGame != nullptr)
		comps.push_back(mNotSpinnerGame);
	if (mCheevos != nullptr)
		comps.push_back(mCheevos);
	if (mNotCheevos != nullptr)
		comps.push_back(mNotCheevos);
	if (mNetplay != nullptr)
		comps.push_back(mNetplay);
	if (mNotNetplay != nullptr)
		comps.push_back(mNotNetplay);
	if (mFavorite != nullptr)
		comps.push_back(mFavorite);
	if (mNotFavorite != nullptr)
		comps.push_back(mNotFavorite);
	if (mHidden != nullptr)
		comps.push_back(mHidden);

	for (auto& md : mdImages)
		if (md.component != nullptr)
			comps.push_back(md.component);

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
