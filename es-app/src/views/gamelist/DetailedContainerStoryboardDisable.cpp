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
	if (mManual == comp)
		mManual->setVisible(false);
	if (mNoManual == comp)
		mNoManual->setVisible(false);
	if (mMap == comp)
		mMap->setVisible(false);
	if (mNoMap == comp)
		mNoMap->setVisible(false);
	if (mSaveState == comp)
		mSaveState->setVisible(false);
	if (mNoSaveState == comp)
		mNoSaveState->setVisible(false);
	if (mKidGame == comp)
		mKidGame->setVisible(false);
	if (mNotKidGame == comp)
		mNotKidGame->setVisible(false);
	if (mGunGame == comp)
		mGunGame->setVisible(false);
	if (mNotGunGame == comp)
		mNotGunGame->setVisible(false);
	if (mWheelGame == comp)
		mWheelGame->setVisible(false);
	if (mNotWheelGame == comp)
		mNotWheelGame->setVisible(false);
	if (mTrackballGame == comp)
		mTrackballGame->setVisible(false);
	if (mNotTrackballGame == comp)
		mNotTrackballGame->setVisible(false);
	if (mSpinnerGame == comp)
		mSpinnerGame->setVisible(false);
	if (mNotSpinnerGame == comp)
		mNotSpinnerGame->setVisible(false);
	if (mCheevos == comp)
		mCheevos->setVisible(false);
	if (mNotCheevos == comp)
		mNotCheevos->setVisible(false);
	if (mNetplay == comp)
		mNetplay->setVisible(false);
	if (mNotNetplay == comp)
		mNotNetplay->setVisible(false);
	if (mFavorite == comp)
		mFavorite->setVisible(false);
	if (mNotFavorite == comp)
		mNotFavorite->setVisible(false);
	if (mHidden == comp)
		mHidden->setVisible(false);

	for (auto& md : mdImages)
		if (md.component == comp)
			md.component->setImage("");
}
